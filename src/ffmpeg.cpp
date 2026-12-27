#include "score.h"
#include <QtNetwork>
#include <private/qzipreader_p.h>

const FfmpegBuild &ffmpegBuild() {
    // One of the Windows builds that ffmpeg.org links to. The version is fixed,
    // so that nothing but this very file can be installed.
    static const FfmpegBuild build{"9.0.2",
                                   QUrl("https://github.com/GyanD/codexffmpeg/releases/download/9.0.2/"
                                        "ffmpeg-9.0.2-essentials_build.zip"),
                                   114768076,
                                   "60f467265b1e312373dbcd92200c2618a74850f98d3d078e94296bb3fa2047ba"};
    return build;
}

static void download(const FfmpegBuild &build, QFile &target, Progress &prog) {
    const auto failed = [](const QString &reason) {
        return say("FFmpegをダウンロードできませんでした。\n", "FFmpeg could not be downloaded.\n") +
               reason;
    };
    QNetworkAccessManager network;
    QNetworkRequest request(build.url);
    request.setTransferTimeout(30000);
    std::unique_ptr<QNetworkReply> reply(network.get(request));
    QCryptographicHash hash(QCryptographicHash::Sha256);
    qint64 size = 0;
    bool written = true;
    const auto take = [&] {
        const auto part = reply->readAll();
        size += part.size();
        hash.addData(part);
        written = written && target.write(part) == part.size();
    };
    QEventLoop loop;
    QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(reply.get(), &QNetworkReply::readyRead, &loop, [&] {
        take();
        prog.percent = int(qMin(size, build.size) * 95 / build.size);
        if (!written || size > build.size)
            loop.quit();
    });
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (prog.cancel)
            loop.quit();
    });
    poll.start(100);
    if (!reply->isFinished())
        loop.exec();
    prog.check();
    if (reply->error() != QNetworkReply::NoError)
        throw failed(reply->errorString());
    take();
    if (!written || !target.flush())
        throw failed(say("空き容量を確認してください。", "Check the free disk space."));
    if (size != build.size || hash.result().toHex() != build.sha256)
        throw failed(say("ファイルの内容が、配布されているものと違います。",
                         "The file differs from the published one."));
}

QString installFfmpeg(const FfmpegBuild &build, const QString &folder, Progress &prog) {
    prog.stage = Progress::Downloading;
    const auto unsaved = say("FFmpegを保存できません。空き容量を確認してください。",
                             "FFmpeg could not be saved. Check the free disk space.");
    const QDir dir(folder);
    if (!dir.mkpath("."))
        throw unsaved;
    QTemporaryDir temp(dir.filePath("download-XXXXXX"));
    QFile archive(temp.filePath("ffmpeg.zip"));
    if (!temp.isValid() || !archive.open(QIODevice::WriteOnly))
        throw unsaved;
    download(build, archive, prog);
    archive.close();
    prog.check();
    // Only the program itself and its licence are needed.
    QZipReader zip(archive.fileName());
    int found = 0;
    for (const auto &info : zip.fileInfoList())
        for (const QString name : {"ffmpeg.exe", "LICENSE"}) {
            if (info.filePath.section('/', -1) != name)
                continue;
            const auto bytes = zip.fileData(info.filePath);
            QSaveFile file(dir.filePath(name));
            if (bytes.isEmpty() || bytes.size() != info.size || !file.open(QIODevice::WriteOnly) ||
                file.write(bytes) != bytes.size() || !file.commit())
                throw unsaved;
            ++found;
        }
    if (found != 2)
        throw unsaved;
    prog.percent = 100;
    return dir.filePath("ffmpeg.exe");
}
