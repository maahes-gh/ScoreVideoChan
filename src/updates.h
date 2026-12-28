#pragma once
#include "score.h"
#include <QUrl>
#include <QVersionNumber>
#include <functional>
#include <optional>

inline const QString homePage = "https://github.com/maahes-gh/ScoreVideoChan";

// A published version of this program.
struct Release {
    QVersionNumber version;
    QUrl page; // where it can be downloaded
};
// Reads the answer of GitHub. Nothing if it does not tell a version.
std::optional<Release> readRelease(const QByteArray &answer);

// Asks GitHub for the newest version of this program. It only sends the question
// and never downloads or installs anything.
class Updates : public QObject {
  public:
    enum class State { Unknown, Asking, Newest, Outdated, Failed };
    State state = State::Unknown;
    Release latest; // valid with Outdated
    std::function<void()> changed;
    QUrl source{"https://api.github.com/repos/maahes-gh/ScoreVideoChan/releases/latest"};

    void ask();

  private:
    void finish(const QByteArray &answer);
    void set(State);
    class QNetworkAccessManager *network = nullptr;
};
