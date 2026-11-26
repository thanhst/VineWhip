#pragma once

namespace Gdiplus {
class Graphics;
class PointF;
}

enum class Intensity { low, normal, crazy };
enum class WhipKind { vine, rattan, leather };

inline constexpr float kWhipImpactMs = 220.0f;
inline constexpr float kWhipEndMs = 500.0f;

void DrawWhipPreview(Gdiplus::Graphics& graphics, Gdiplus::PointF cursor, WhipKind kind);
void DrawWhipStrike(Gdiplus::Graphics& graphics, Gdiplus::PointF source, Gdiplus::PointF target,
                    float elapsedMs, WhipKind kind, Intensity intensity);
