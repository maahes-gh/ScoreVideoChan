#pragma once
#include "concerns.h"
#include "widgets.h"

// Tells before the export what may be wrong with the video. It looks for it in the background,
// so the window stays free.
class ConcernList : public QWidget {
  public:
    ConcernList();
    ~ConcernList() override;
    using Work = std::function<QList<Concern>()>;
    // Only the last of several requests is shown. The work runs on another thread.
    void look(Work);
    void settle() { pool.waitForDone(); } // before its data changes
    std::function<void(int ms)> go;       // to the place in the video, without it there are no buttons
    std::function<void()> shown = [] {};

  private:
    void start();
    void list(const QList<Concern> &);
    static constexpr int most = 3; // rows, the others are only counted

    QVBoxLayout *rows = new QVBoxLayout;
    QTimer pause; // while the settings still change
    Work next;
    bool working = false;
    std::optional<QStringList> told;
    QThreadPool pool; // the last member: it waits for the work before the rest goes away
};
