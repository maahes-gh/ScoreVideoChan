#pragma once
#include "widgets.h"

// Where something is going to be saved, with a button for another place. Nothing is
// written before the export begins.
class SaveBox : public QWidget {
  public:
    SaveBox();
    // Asks for another file, which is empty if there is none.
    std::function<QString(const QString &)> ask;
    std::function<void()> changed;
    void set(const Target &);
    const Target &target() const { return now; }

  protected:
    void resizeEvent(QResizeEvent *) override;

  private:
    void showPath();
    Target now;
    QLabel *path = new QLabel;
};
