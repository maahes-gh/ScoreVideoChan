#pragma once
#include "widgets.h"

// Minutes and seconds with one place behind the point, like 1:05.3. The value is in ms.
class TimeBox : public SpinBox {
  public:
    explicit TimeBox(int longest);

  protected:
    QString textFromValue(int) const override;
    int valueFromText(const QString &) const override;
    QValidator::State validate(QString &, int &) const override;
};

// Chooses the part of the piece that is exported: all of it, some measures, a stretch
// of time, the title, the end card, or one section between two rehearsal marks.
class ExtentBox : public QWidget {
  public:
    // Without cards, the title and the end card are not offered by themselves.
    ExtentBox(Data, const Plan &whole, bool cards = true);
    std::function<void()> changed, released; // an end that was dragged
    void set(const Extent &);
    void setTail(int ms); // the card that follows the part in any case, 0 if there is none
    void set(int start, int end) { set(nearest(start, end)); }     // in ms of the video
    void pick(int start, int end) { choose(nearest(start, end)); } // as if it was done by hand
    const Extent &extent() const { return now; }
    Plan part() const { return cut(whole, now, data->music); }
    int length() const { // in ms
        const auto shown = part();
        return shown.to - shown.from;
    }
    bool dragging() const;    // an end is being moved with the mouse
    bool takesArrows() const; // to move an end

  private:
    class Strip;
    void choose(const Extent &);
    void chooseSection(int index);
    void moveEnd(bool last, int ms);
    Extent nearest(int from, int to) const;
    int numberAt(int ms) const;
    void refresh();
    int sectionNow() const;
    QWidget *addPair(QWidget *first, const QString &middle, QWidget *second, const QString &last);

    Data data;
    const Plan whole;
    Extent now;
    int tail = 0;
    bool updating = false;
    QList<QPair<int, int>> sections; // from and to in ms of the video, as in the list
    ComboBox *kind = new ComboBox, *section = new ComboBox;
    SpinBox *first, *last;
    TimeBox *from, *to;
    QWidget *bars, *times;
    Strip *strip;
    QLabel *words = new QLabel;
};
