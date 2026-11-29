/*
 * Pokémon Crystal VC (3DS): trainer ID (TID) tables. The TID of a new game depends only on the language and on the
 * frames of two presses: the press that skips the intro (held until the main menu) and the NEW GAME press. Every
 * (setting, NEW GAME poll) -> TID pair comes from the VC-faithful core (vccore.c) and is shipped as a table
 * (Resources/Gen2/tid_tables.bin, made by make_tid_tables.py; Victor 2026-11-29: ship tables). Checked in Azahar 12/12
 * and against 15 retail TIDs (research doc gen2-vc-tid-RESULTS.md).
 *
 * Settings (first press):
 *  - S0: hold A from the VC Reset until the main menu (the Gen 2 standard);
 *  - S1-S11: press and hold A inside one of 11 intro windows (the game buffers the press to the end of the window);
 *  - exact frame k (219-594): press and hold A on that frame, during the GAME FREAK logo.
 * NEW GAME: the menu reads the pad every 4 frames; a press (held >= 4 frames) read in frames p-3..p is taken at poll p,
 * and the ID is written 13 frames later. Frames count from the first emulated frame (VC Reset confirm + the player's
 * calibration), 59.8312 fps, as in the Celebi tool.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#ifndef TIDTABLES_HPP
#define TIDTABLES_HPP

#include <bitset>
#include <cstdint>
#include <string>
#include <vector>

namespace Gen2
{
    /// How precise a plan must be, easiest first (Victor 2026-11-29: results are ranked by this class)
    enum class TidPrecision : std::uint8_t
    {
        NewGameOnly = 0, ///< S0: only the NEW GAME press is timed
        WideWindow = 1, ///< NEW GAME + an intro window >= 40 frames
        NarrowWindow = 2, ///< NEW GAME + an intro window < 40 frames (S1, 20 frames)
        TwoFramePerfect = 3 ///< exact first frame + NEW GAME
    };

    /// One first-press setting of a language and its table of TIDs by NEW GAME poll
    struct TidSetting
    {
        std::uint8_t kind; ///< 0 = hold A from Reset (S0), 1 = intro window, 2 = exact frame
        std::uint8_t index; ///< S index for kinds 0 and 1
        std::uint16_t first; ///< first frame of the first press (exact frame k for kind 2; 0 for S0)
        std::uint16_t last; ///< last frame of the first press window (k for kind 2)
        std::uint32_t p0; ///< first NEW GAME poll
        std::uint32_t count; ///< polls p0, p0 + 4, ...
        const std::uint16_t *tids; ///< count TIDs

        TidPrecision precision() const;
        /// "S0", "S4", "Frame 462"
        std::string name() const;
        /// Last poll of the table
        std::uint32_t lastPoll() const
        {
            return p0 + 4 * (count - 1);
        }
        /// TID for a NEW GAME press read at frame f (first poll >= f); -1 outside the table
        int tidForPress(std::uint32_t f) const;
    };

    /// A plan that gives an obtained TID, and how far it is from the planned presses (Finder)
    struct TidMatch
    {
        std::uint16_t setting; ///< index into TidTables::settings(lang)
        std::uint32_t poll; ///< NEW GAME accepted at this poll
        int firstOffset; ///< first press: frames from the planned frame to the setting's window (0 inside)
        int newGameOffset; ///< NEW GAME: frames from the planned frame to the poll's window poll-3..poll (0 inside)
    };

    /// One way to get a TID: a setting and the NEW GAME poll
    struct TidPlan
    {
        std::uint16_t tid;
        std::uint16_t setting; ///< index into TidTables::settings(lang)
        std::uint32_t poll; ///< NEW GAME accepted at this poll: press read in frames poll-3..poll
    };

    class TidTables
    {
    public:
        static constexpr double FPS = 59.8312;
        static constexpr int PERIOD = 4; ///< frames between menu polls
        static constexpr int LATENCY = 13; ///< frames from the accepting poll to the ID write
        static constexpr int AIM = 2; ///< aim the NEW GAME press at poll - AIM (accepted: poll-3..poll)
        static constexpr int NARROW = 40; ///< windows shorter than this many frames are "narrow"
        static constexpr int TIMER_LEAD = 12; ///< PokeTimerPlus beeps this many frames before a press, as in the Celebi window

        /// Parses a tid_tables.bin image (copied). False and a message when it is not a valid file.
        bool load(const std::uint8_t *data, std::size_t size, std::string *error = nullptr);
        bool loaded() const
        {
            return !langs.empty();
        }

        /// Language codes in file order: fr de it es en jp
        std::vector<std::string> languages() const;
        /// Settings of a language: S0..S11 then the exact frames; empty for an unknown language
        const std::vector<TidSetting> &settings(const std::string &lang) const;

        /**
         * Every plan giving one of the wanted TIDs, NEW GAME no later than maxSeconds after the first frame, for the
         * precision classes in `classes` (bit i = TidPrecision i). Sorted by precision class, then NEW GAME poll.
         */
        std::vector<TidPlan> search(const std::string &lang, const std::bitset<65536> &want, double maxSeconds,
                                    unsigned classes = 0xf) const;
        /// TIDs of one setting by NEW GAME poll, for polls whose aimed press time is in [fromSeconds, toSeconds]
        std::vector<TidPlan> browse(const std::string &lang, std::uint16_t setting, double fromSeconds, double toSeconds) const;

        /**
         * Plans giving `tid` whose first press is within maxFirstOffset frames of plannedFirst (0 = A held from the Reset),
         * any NEW GAME frame in the tables. Sorted by |first offset| + |NEW GAME offset|, nearest first.
         */
        std::vector<TidMatch> find(const std::string &lang, std::uint16_t tid, std::uint32_t plannedFirst, std::uint32_t plannedNewGame,
                                   std::uint32_t maxFirstOffset) const;

        /// Frame the first press is aimed at: window centre or exact frame; -1 for S0 (A held from the Reset)
        static int firstAim(const TidSetting &s);
        /**
         * PokeTimerPlus phases of a plan (frames, timer started on the Reset confirm, beeps TIMER_LEAD frames before each
         * press): {first press beep, NEW GAME beep - first press beep}; S0: {NEW GAME beep}.
         */
        static std::vector<int> phases(const TidSetting &s, std::uint32_t poll);

        /// Seconds from the first emulated frame to frame f
        static double seconds(double f)
        {
            return f / FPS;
        }
        /// Frame the NEW GAME press is aimed at for a poll
        static std::uint32_t aimFrame(std::uint32_t poll)
        {
            return poll - AIM;
        }

    private:
        std::vector<std::uint8_t> bytes;
        std::vector<std::pair<std::string, std::vector<TidSetting>>> langs;
    };
}

#endif // TIDTABLES_HPP
