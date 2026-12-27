#pragma once
#include "picker.h"
#include <QFontDatabase>
#include <QThreadPool>

// Shows the thumbnail and its settings. Every change is drawn at once.
class ThumbnailDialog : public QDialog {
  public:
    ThumbnailDialog(QWidget *parent, Data, const Cover &, const QString &folder);
    // Writes the picture and returns the text for the line below the settings.
    std::function<QString(const QImage &)> save;
    const Cover &cover() const { return settings; }
    const QString &folder() const { return figureFolder; }

  protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;

  private:
    void buildSettings(QVBoxLayout *);
    void buildButtons(QVBoxLayout *);
    void addFont(QFormLayout *, const QString &label, QFontDatabase::WritingSystem, const QString &usual,
                 QString Cover::*);
    QSpinBox *addSpin(QFormLayout *, const QString &, int low, int high, int step, int Cover::*);
    void savePicture();
    void setFigure(const QString &file);
    void setBackground(const QString &key);
    QString backgroundKey() const;
    void changed();
    void draw();

    Data data;
    Cover settings;
    QString figureFolder;
    std::shared_ptr<Thumbnail> painter;
    Picker *backgrounds;
    QImage image; // drawn with the current settings unless painting
    bool painting = false, again = false;
    bool waiting = false; // saves as soon as the drawing is done
    QPoint grabbed;

    Canvas *canvas = new Canvas;
    QLineEdit *title = new QLineEdit, *subtitle = new QLineEdit;
    QPushButton *choose = new QPushButton, *remove = new QPushButton, *saveButton = new QPushButton;
    QSpinBox *zoom, *dx, *dy;
    QLabel *note = new QLabel;
    QThreadPool pool; // the last member: it waits for the drawing before the rest goes away
};
