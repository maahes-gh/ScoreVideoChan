#pragma once
#include "partdialog.h"
#include "picker.h"
#include "templatebar.h"

// Shows the thumbnail and its settings. Every change is drawn at once.
class ThumbnailDialog : public PartDialog<Cover> {
  public:
    ThumbnailDialog(QWidget *parent, Data, const Cover &, const QString &folder);
    // Writes the picture and returns the text for the line below the settings.
    std::function<QString(const QImage &)> save;
    const QString &folder() const { return figureFolder; }

  protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void buildSettings(QVBoxLayout *) override;
    void buildButtons(QVBoxLayout *) override;
    Cover written() const override;
    void moveThird(QPointF way, double reach) override;
    void refresh() override;
    void draw() override;
    std::optional<Back> back(const Copy &, const std::function<QString(Cover &)> &) override;

  private:
    void addFigure(QVBoxLayout *);
    void addBackground(QVBoxLayout *);
    void savePicture();
    void setFigure(const QString &file);
    void setBackground(const QString &key);
    QString backgroundKey() const;
    Cover usual() const;              // the first settings with the present texts and character
    void forget(const QString &file); // it is gone; no step back may lead to it

    Data data;
    QString figureFolder;
    std::shared_ptr<Thumbnail> painter;
    Picker *backgrounds;
    QImage image;         // drawn with the current settings unless painting
    bool waiting = false; // saves as soon as the drawing is done
    QString matched;      // the character whose colours the list of backgrounds shows
    QPushButton *choose = new QPushButton, *remove = new QPushButton, *saveButton = new QPushButton,
                *match = new QPushButton;
    QList<SpinBox *> figureInputs;
    TemplateBar *templates = new TemplateBar(Templates::Thumbnails);
    QThreadPool pool; // the last member: it waits for the drawing before the rest goes away
};
