#pragma once
#include <QImage>
#include <QSemaphore>
#include <QThreadPool>
#include <atomic>

// Work that several processors can share.

inline int helpers(int most) { return qBound(1, QThread::idealThreadCount() / 2, most); }

// Does something for every number below a count, whoever is free takes the next one. The
// work must not throw.
template <class F> void each(int count, int most, F work) {
    std::atomic_int next = 0;
    const auto go = [&] {
        for (int i; (i = next++) < count;)
            work(i);
    };
    QSemaphore done;
    int started = 0;
    for (int i = 1; i < qMin(count, helpers(most)); ++i)
        if (QThreadPool::globalInstance()->tryStart([&] {
                go();
                done.release();
            }))
            ++started;
    go();
    done.acquire(started);
}

// Shares the rows of a picture among up to four processors. Some rows are more work than
// others, so there are more parts than processors.
template <class F> void inParts(int from, int to, F work) {
    const int most = helpers(4), count = qBound(1, to - from, most > 1 ? most * 3 : 1);
    const auto edge = [=](int i) { return from + (to - from) * i / count; };
    each(count, most, [&](int i) { work(edge(i), edge(i + 1)); });
}

// The rows of an image for all of them. Asking for them one by one would let everyone make
// a copy of an image that is still shared.
struct Rows {
    explicit Rows(QImage &image) : first(image.bits()), step(image.bytesPerLine()) {}
    QRgb *operator[](int y) const { return reinterpret_cast<QRgb *>(first + y * step); }
    uchar *const first;
    const qsizetype step;
};
