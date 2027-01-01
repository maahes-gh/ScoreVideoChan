#pragma once
#include "caption.h"
#include "widgets.h"

// Writes the description that goes with a video. What it says is on the left, the text
// that comes out of it on the right.
class CaptionDialog : public QDialog {
  public:
    // The plan is the part of the piece that is in the video.
    CaptionDialog(QWidget *parent, Data, const Plan &, const Caption &, const CaptionStyle &);
    const Caption &result() const { return caption; }
    const CaptionStyle &style() const { return look; }
    // Writes the text and returns what to tell, or nothing.
    std::function<QString(const QString &)> save;

  private:
    void addHeading(QVBoxLayout *);
    void addFacts(QVBoxLayout *);
    void addWords(QVBoxLayout *);
    void addChapters(QVBoxLayout *);
    void addFooter(QVBoxLayout *);
    CheckBox *addSwitch(QFormLayout *, const QString &, bool CaptionStyle::*);
    QPlainTextEdit *addLines(QFormLayout *, const QString &name, const QString &hint, QString &);
    QVBoxLayout *buildResult();
    void refresh();
    int seconds() const { return (plan.to - plan.from) / 1000; }

    Data data;
    const Plan plan;
    Caption caption;
    CaptionStyle look;
    QPlainTextEdit *text = new QPlainTextEdit;
    QLineEdit *heading = new QLineEdit;
    FieldLabel *headingLabel = nullptr;
    ComboBox *forms = new ComboBox;
    QLabel *count = new QLabel, *note = new QLabel, *length = new QLabel;
    struct Row { // of a chapter
        int mark;
        CheckBox *used;
        QComboBox *name;
    };
    QList<Row> rows;
};
