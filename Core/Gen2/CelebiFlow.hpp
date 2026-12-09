/*
 * GS Ball Celebi (Crystal VC): the release hunt logic. One night (in-game 00:00-03:59) from the first calibration attempt to
 * the shiny, as accepted in the crystal-vc-celebi research (decisions 34, 44, 47, 51, 52, 57, 60, 64, 65, 73):
 *  - calibration: a Bayesian posterior over (Kenji 1 / 2, timer offset X -40..40) after every attempt from the 2nd; accepted at
 *    P(Kenji*, X*) >= 0.9 and P(Kenji*) >= 0.999 with no core fit of another Kenji / X explaining every attempt (the guarded early
 *    stop); at 10 attempts the core's verdict. A 3-carry fit at the 20 s reset moves the hunt to an 8 s reset (TWOSEC 6).
 *  - a session posterior over the save's clock offset (Oh class, Om, Os) from every calibration and hunt attempt (T2): each hunt
 *    attempt uses the setup of the most likely carry count at its read time, and the reset second with the lowest risk of a
 *    seconds carry inside the read window (LRESET).
 *  - the hunt: the core's joint (residual x F) switch rule per setup with the calibration's residual prior, "move your timer"
 *    above 0.5; recalibrate when 2 of a setup's last 3 attempts, or 3 of the last 4 attempts, fit no plan DV (decision 60).
 *  - in-game hour 00 is planned as hour 01 (decision 34, option (c)); IT: no count-2 hunts at xx:00-xx:09 of hours 01-03
 *    (decision 57) and the 00:30 count-0 setups at hour 00 (decision 40).
 * Port of the t54 / t55 simulator's tool (runs/t55/sim/ts55.cpp, Player::calibrationTwo / calibration / bcalPost / huntOracle) at
 * the accepted knobs (ALIAS 1, TWOSEC 6, R2 8, LEARN 1, LHIST 1, BCAL 900, BWIN 0, BKEN 999, BAGREE 1, HPOL 2, HTHETA 500,
 * LRESET 1, LWAIT 0, MISRECK 3 / 4, K0CAL 0). Gate: the simulator driving this class gives its own players' results, player for
 * player (runs/t56).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#ifndef CELEBIFLOW_HPP
#define CELEBIFLOW_HPP

#include <Core/Gen2/CelebiPack.hpp>
#include <Core/Gen2/CelebiTool.hpp>
#include <array>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace Gen2
{
    constexpr double FLOW_DELAY = 1.516; // s from the Reset confirm to frame 0
    constexpr double FLOW_READ = 12.2; // s from frame 0 to the map load's clock read
    constexpr int FLOW_W1 = 20, FLOW_W2 = 8; // reset seconds after the in-game minute changes
    constexpr int FLOW_NIGHT_END = 240; // in-game minutes from 00:00: the hunt ends at 04:00

    /// The pack data the flow reads (the Kenji 1 / 2 grids only: decision 73), with the per-setup switch-rule likelihoods.
    struct FlowTables
    {
        Plan plan;
        Visible v;
        std::string lang;
        GridCache cal, flag; // g_0_ (raw Kenji 0) grids left out
        std::vector<PackSetup> setups;
        std::string dir, variant;
        bool itSkip = false; // decision 57
        struct Rates
        {
            JointModel lik;
            std::array<std::set<std::uint16_t>, 2> dvs; // per plan: every DV of its switch grids (misfit test)
            std::set<int> S1, S2;
        };
        const PackSetup *setup(int kenji, int k, bool hour00) const;
        std::shared_ptr<const Rates> rates(const PackSetup &s) const;
        static std::shared_ptr<FlowTables> fromPack(const Pack &p, const Visible &v);

    private:
        mutable std::mutex mu;
        mutable std::map<const PackSetup *, std::shared_ptr<Rates>> cache;
    };

    class CelebiFlow
    {
    public:
        enum class Ask
        {
            Calibrate, // a calibration attempt (plan 0 / 0 / 1933)
            Hunt, // a hunt attempt on the given setup and plan
            Wait, // no attempt in this in-game minute (free): wait for the next minute
            Resave, // save the game again, then resaved()
            Recalibrate, // the hunt stops here: acknowledge(), then calibration attempts
            NightOver, // 04:00: no shiny tonight (decision 72)
            Done // shiny
        };
        struct Next
        {
            Ask ask = Ask::Calibrate;
            int resetSecond = FLOW_W1; // seconds after the in-game minute changes (rule B: 1)
            char rule = 'A';
            int timerMs = 0; // the PokeTimerPlus calibration for this attempt
            int kenji = 0, k = 0, plan = 0, move = 0; // hunt: setup class, carry count, plan 1 / 2, timer move in frames (this advice)
            const PackSetup *setup = nullptr;
            std::string why; // Wait: "count 2 at :00-:09" / "no setup"
        };
        struct Outcome
        {
            bool shiny = false, leftOut = false, accepted = false, newRound = false, recalibrate = false;
        };

        CelebiFlow(std::shared_ptr<const FlowTables> t, int timerMs);

        /// What to do for an attempt at in-game minute `tmin` (0 = 00:00 ... 239 = 03:59). No state change.
        Next peek(int tmin) const;
        /// Records the attempt made at `tmin` as peek(tmin) asked (Calibrate / Hunt), with Celebi's stats. Stats only a shiny has
        /// (shinyStats) end the night as Done on any attempt, calibration ones included.
        Outcome add(int tmin, const std::array<int, 6> &stats);
        /// After Ask::Recalibrate at `tmin`: the hunt ends, calibration attempts follow (timer = the hunt's timer).
        void acknowledge(int tmin);
        /// After Ask::Resave: the player saved again (new F). The hunt history starts again; the same night is the re-save's
        /// in-game day, so no daily reset runs and every class behaves as Kenji >= 2 (SPEC 2.4, unless `keepKenji`).
        void resaved(int tmin);

        bool hunting() const
        {
            return phase == Phase::Hunt;
        }
        bool shiny() const
        {
            return phase == Phase::Shiny;
        }
        int timer() const
        {
            return timerMs;
        } // the calibration timer (calibration attempts)
        int huntTimer() const
        {
            return timerFor(timerMs, calX, moved);
        }
        int calibrationKenji() const
        {
            return kenji;
        }
        int calibrationX() const
        {
            return calX;
        }
        int movedFrames() const
        {
            return moved;
        } // timer moves since the calibration (frames)
        int attemptsInRound() const
        {
            return static_cast<int>(att.size());
        }
        int roundTarget() const
        {
            return static_cast<int>(want);
        }
        const std::array<double, 5> &residualPrior() const
        {
            return rPri;
        }
        /// P(carry count k) of a read at in-game second-of-night T (uniform before the first calibration).
        std::array<double, 4> countPosterior(double T) const;
        /// For a replay: the events (attempt / acknowledge / resave) as JSON, and the flow they give.
        const nlohmann::json &events() const
        {
            return log;
        }
        static std::optional<CelebiFlow> replay(std::shared_ptr<const FlowTables> t, int timerMs, const nlohmann::json &events);

        bool keepKenji = false; // test / simulator parity: a re-save keeps the calibrated class (the t54 sims' model)
        int calibrations = 0, recalibrations = 0, resaves = 0;

    private:
        enum class Phase
        {
            Calibrate,
            Hunt,
            Shiny
        };
        enum class Stage
        {
            RoundA,
            RoundB,
            Free
        };
        std::shared_ptr<const FlowTables> T;
        Phase phase = Phase::Calibrate;
        Stage stage = Stage::RoundA;
        int timerMs = 0, resetSecond = FLOW_W1, firstW = FLOW_W1;
        // calibration round
        std::vector<Attempt> att;
        std::vector<double> calT;
        std::size_t want = 2;
        char rule = 'A';
        std::optional<CalOutcome> last;
        // hunt
        int kenji = 1, calX = 0, moved = 0;
        char huntRule = 'A';
        std::map<int, std::vector<HuntAttempt>> hist;
        std::deque<int> gmis;
        // session posterior (T2) and the residual prior
        std::vector<double> lw;
        std::array<double, 5> rPri { .02, .08, .8, .08, .02 };
        nlohmann::json log = nlohmann::json::array();

        struct BPost
        {
            int ke = 1, x = 0;
            double mass = 0, kmass = 0;
        };
        static int hIdx(int oh, int om, int os)
        {
            return (oh * 60 + om) * 60 + os;
        }
        void learnInit();
        void learnCal(const CalOutcome &r);
        void learnHunt(double T, int k, bool fit);
        BPost bcalPost(const std::vector<Attempt> &a);
        void fixBand(CalOutcome &r) const;
        void roundBegin();
        void startCalibration(bool recal);
        void evaluate(Outcome &o);
        void roundAccepted(const CalOutcome &r);
        void roundEnded(Outcome &o);
        void startHunt(const CalOutcome &r);
        void recalibrate();
        int lresetChoice() const;
        struct HuntPlan
        {
            Next n;
            int histKey = 0;
            double Tn = 0;
            std::shared_ptr<const FlowTables::Rates> rt;
        };
        HuntPlan huntPlan(int tmin) const;
    };

    /// The tool's label of an in-game minute (hour 00 is planned as hour 01: decision 34 (c)).
    std::string flowLabel(int tmin);
}

#endif // CELEBIFLOW_HPP
