#include "editor.h"

// Qt only has these few words of its own in the windows of this program.
class QtWords : public QTranslator {
  public:
    bool isEmpty() const override { return false; }
    QString translate(const char *, const char *source, const char *, int) const override {
        static const QHash<QString, QString> words{
            {"&Undo", "元に戻す(&U)"},    {"&Redo", "やり直す(&R)"},         {"Cu&t", "切り取り(&T)"},
            {"&Copy", "コピー(&C)"},      {"&Paste", "貼り付け(&P)"},        {"Delete", "削除"},
            {"Select All", "すべて選択"}, {"&Select All", "すべて選択(&S)"}, {"&Step up", "増やす(&U)"},
            {"Step &down", "減らす(&D)"}};
        return english ? QString() : words.value(QString::fromUtf8(source));
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("ScoreVideoChan");
    app.setApplicationName("ScoreVideoChan");
    app.setApplicationVersion(VERSION);
    app.setStyle("Fusion");
    app.setWindowIcon(QIcon(":/src/app.ico"));
    chooseLanguage(QSettings());
    Player::prepare();
    QtWords words;
    app.installTranslator(&words);
    auto editor = new Editor;
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->show();
    QTimer::singleShot(0, editor, [editor, file = app.arguments().value(1)] { editor->startup(file); });
    return app.exec();
}
