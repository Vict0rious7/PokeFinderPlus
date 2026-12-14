/*
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * PokeFinderPlus: new file.
 */

#include "SeedApiClient7.hpp"
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include <memory>

namespace SeedApiClient7
{
    QString baseUrl()
    {
        QSettings setting;
        QString url = setting.value(SETTING_URL).toString().trimmed();
        return url.isEmpty() ? QString::fromUtf8(SeedApi7::DEFAULT_BASE_URL.data(), SeedApi7::DEFAULT_BASE_URL.size()) : url;
    }

    SeedApi7::Status lookup(SeedApi7::Game game, SeedApi7::Screen screen, const std::vector<u8> &needles,
                            std::vector<SeedApi7::Result> &results)
    {
        results.clear();
        std::string url = SeedApi7::url(baseUrl().toStdString(), game, screen, needles);
        if (url.empty())
        {
            return SeedApi7::Status::NoResult;
        }

        QNetworkAccessManager manager;
        QNetworkRequest request(QUrl(QString::fromStdString(url)));
        request.setTransferTimeout(TIMEOUT_SECONDS * 1000);
        std::unique_ptr<QNetworkReply> reply(manager.get(request));

        QEventLoop loop;
        QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        if (reply->error() != QNetworkReply::NoError)
        {
            return SeedApi7::Status::Unavailable;
        }
        return SeedApi7::parse(reply->readAll().toStdString(), game, screen, needles, results);
    }
}
