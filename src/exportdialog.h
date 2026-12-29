#pragma once
#include "savebox.h"

// A last look at how the video is written. The range is chosen in the main window, where
// the preview can be seen.
class ExportDialog : public QDialog {
  public:
    ExportDialog(QWidget *parent, int fps, const QString &range, const Target &);
    int fps() const { return rate->currentIndex() ? 60 : 30; }
    // Whether the file may be written, with a question if there is one already
    std::function<bool(const Target &)> allowed;
    std::function<void()> chooseRange; // after the dialog has gone
    SaveBox *const place = new SaveBox;

  private:
    ComboBox *rate;
};

// The choice between the frame rates.
ComboBox *rateBox(int fps);
