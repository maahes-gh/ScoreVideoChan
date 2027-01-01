#pragma once
#include "score.h"

// What makes the compressed pictures of a video. A graphics card is quicker, but for the same
// quality its files are larger than those of the processor.
namespace Encoders {
enum Kind { Processor, Nvidia, Intel, Amd, Windows };
inline constexpr std::array cards{Nvidia, Intel, Amd, Windows}; // in the order in which they are tried
QStringList arguments(Kind);
// The first card that can compress pictures of this size, or the processor if none can. It is
// asked for a moment of video each, which takes a second or two.
Kind best(const QString &ffmpeg, QSize, Progress &);
} // namespace Encoders

// A picture as video has it: how light every pixel is, and one colour for four of them (NV12),
// in the numbers of HD video (BT.709). Width and height have to be even.
QByteArray planar(const QImage &);
