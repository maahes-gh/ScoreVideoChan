#include "updates.h"
#include <QtNetwork>

std::optional<Release> readRelease(const QByteArray &answer) {
    const auto release = QJsonDocument::fromJson(answer).object();
    auto tag = release.value("tag_name").toString();
    if (tag.startsWith('v'))
        tag.remove(0, 1);
    qsizetype end = 0;
    const auto version = QVersionNumber::fromString(tag, &end);
    if (version.isNull() || end != tag.size()) // a test version such as 1.0.0-beta
        return {};
    // Only a page of this program is ever opened.
    const auto page = release.value("html_url").toString();
    return Release{version,
                   QUrl(page.startsWith(homePage + "/releases/") ? page : homePage + "/releases")};
}

void Updates::ask() {
    if (state == State::Asking)
        return;
    set(State::Asking);
    if (!network)
        network = new QNetworkAccessManager(this);
    QNetworkRequest request(source);
    request.setHeader(QNetworkRequest::UserAgentHeader, "ScoreVideoChan"); // GitHub wants a name
    request.setTransferTimeout(10000);
    auto reply = network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        finish(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

void Updates::finish(const QByteArray &answer) {
    const auto release = readRelease(answer);
    if (!release)
        return set(State::Failed);
    latest = *release;
    const auto own = QVersionNumber::fromString(QCoreApplication::applicationVersion()).normalized();
    set(latest.version.normalized() > own ? State::Outdated : State::Newest);
}

void Updates::set(State next) {
    state = next;
    if (changed)
        changed();
}
