#include "Overlay.h"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {

using namespace Gdiplus;

const Color kInk(32, 24, 43);

struct WhipStyle {
    Color body;
    Color accent;
    float width;
    float flex;
};

const WhipStyle& StyleFor(WhipKind kind)
{
    static const WhipStyle vine{Color(73, 168, 94), Color(198, 245, 122), 4.6f, 22.0f};
    static const WhipStyle rattan{Color(234, 180, 107), Color(255, 226, 165), 3.4f, 8.0f};
    static const WhipStyle leather{Color(191, 97, 79), Color(255, 173, 127), 4.2f, 30.0f};
    switch (kind) {
    case WhipKind::rattan: return rattan;
    case WhipKind::leather: return leather;
    default: return vine;
    }
}

using Curve = std::array<PointF, 4>;

float Clamp01(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

float EaseOut(float progress)
{
    const float remaining = 1.0f - Clamp01(progress);
    return 1.0f - remaining * remaining * remaining;
}

PointF Mix(PointF a, PointF b, float progress)
{
    return {std::lerp(a.X, b.X, progress), std::lerp(a.Y, b.Y, progress)};
}

Color Fade(Color color, float opacity)
{
    return Color(static_cast<BYTE>(color.GetAlpha() * Clamp01(opacity)),
        color.GetRed(), color.GetGreen(), color.GetBlue());
}

void RoundedPen(Pen& pen)
{
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
}

PointF Along(const Curve& curve, float t)
{
    const PointF a = Mix(curve[0], curve[1], t);
    const PointF b = Mix(curve[1], curve[2], t);
    const PointF c = Mix(curve[2], curve[3], t);
    return Mix(Mix(a, b, t), Mix(b, c, t), t);
}

void DrawCord(Graphics& graphics, const Curve& curve, WhipKind kind, float opacity,
              float scale, bool trail = false)
{
    const auto& style = StyleFor(kind);
    Pen body(Fade(trail ? style.accent : style.body, opacity), style.width * scale);
    RoundedPen(body);
    if (trail) {
        graphics.DrawBezier(&body, curve[0], curve[1], curve[2], curve[3]);
        return;
    }

    Pen edge(Fade(kInk, opacity), (style.width + 2.4f) * scale);
    RoundedPen(edge);
    graphics.DrawBezier(&edge, curve[0], curve[1], curve[2], curve[3]);
    graphics.DrawBezier(&body, curve[0], curve[1], curve[2], curve[3]);

    if (kind == WhipKind::leather) {
        body.SetColor(Fade(style.accent, opacity));
        body.SetWidth(2.0f * scale);
        const PointF grip = Along(curve, 0.12f);
        graphics.DrawLine(&body, curve[0], grip);
        return;
    }

    SolidBrush leaf(Fade(style.accent, opacity));
    Pen band(Fade(Color(144, 91, 55), opacity), 1.4f * scale);
    RoundedPen(band);
    for (int index = 0; index < 5; ++index) {
        const float t = 0.17f + static_cast<float>(index) * 0.15f;
        const PointF joint = Along(curve, t);
        const PointF before = Along(curve, t - 0.03f);
        const PointF after = Along(curve, t + 0.03f);
        const float dx = after.X - before.X;
        const float dy = after.Y - before.Y;
        const float length = std::hypot(dx, dy);
        if (length < 0.1f) {
            continue;
        }
        if (kind == WhipKind::rattan) {
            const float nx = -dy * 1.7f * scale / length;
            const float ny = dx * 1.7f * scale / length;
            graphics.DrawLine(&band, joint.X - nx, joint.Y - ny, joint.X + nx, joint.Y + ny);
        } else {
            const float side = index % 2 == 0 ? 1.0f : -1.0f;
            const auto saved = graphics.Save();
            graphics.TranslateTransform(joint.X, joint.Y);
            graphics.RotateTransform(std::atan2(dy, dx) * 180.0f / std::numbers::pi_v<float> + side * 42.0f);
            graphics.FillEllipse(&leaf, 0.0f, -2.1f * scale, 9.0f * scale, 4.2f * scale);
            graphics.Restore(saved);
        }
    }
}

Curve StrikeCurve(PointF source, PointF target, float ms, float flex)
{
    constexpr float recoverMs = kWhipImpactMs + 28.0f;
    float reach;
    if (ms < 100.0f) {
        reach = std::lerp(0.26f, 0.15f, Clamp01(ms / 100.0f));
    } else if (ms < kWhipImpactMs) {
        reach = std::lerp(0.15f, 1.0f, EaseOut((ms - 100.0f) / (kWhipImpactMs - 100.0f)));
    } else {
        reach = std::lerp(1.0f, 0.15f, EaseOut((ms - recoverMs) / (kWhipEndMs - recoverMs)));
    }
    PointF tip = Mix(source, target, reach);
    tip.Y -= flex * 0.32f * std::sin(reach * std::numbers::pi_v<float>);
    return {source, {std::lerp(source.X, tip.X, 0.25f), source.Y + flex},
        {std::lerp(source.X, tip.X, 0.75f), tip.Y - flex * 0.8f}, tip};
}

void DrawBurst(Graphics& graphics, float ms, int sparkCount, const WhipStyle& style)
{
    const float age = ms - kWhipImpactMs;
    const float opacity = 1.0f - Clamp01(age / 265.0f);
    if (age < 100.0f) {
        const float radius = 5.0f + 16.0f * EaseOut(age / 100.0f);
        std::array<PointF, 18> star;
        for (size_t i = 0; i < star.size(); ++i) {
            const float angle = static_cast<float>(i) * std::numbers::pi_v<float> / 9.0f;
            const float r = radius * (i % 2 == 0 ? 1.0f : 0.55f);
            star[i] = {r * std::cos(angle), r * std::sin(angle)};
        }
        const float flash = 1.0f - Clamp01(age / 100.0f);
        SolidBrush fill(Fade(style.accent, flash));
        Pen edge(Fade(kInk, flash), 2.5f);
        RoundedPen(edge);
        graphics.FillPolygon(&fill, star.data(), static_cast<int>(star.size()));
        graphics.DrawPolygon(&edge, star.data(), static_cast<int>(star.size()));
    }

    Pen spark(Fade(style.accent, opacity), 2.8f);
    RoundedPen(spark);
    for (int i = 0; i < sparkCount; ++i) {
        const float angle = static_cast<float>(i) * 2.39996f;
        const float range = 18.0f + 5.0f * static_cast<float>(i % 5);
        const float distance = 6.0f + range * EaseOut(age / 280.0f);
        const float tail = distance - 5.0f - static_cast<float>(i % 3) * 2.0f;
        const float drop = 0.00012f * age * age;
        const float dx = std::cos(angle);
        const float dy = std::sin(angle);
        graphics.DrawLine(&spark, tail * dx, tail * dy + drop,
            distance * dx, distance * dy + drop);
    }
}

} // namespace

void DrawWhipPreview(Gdiplus::Graphics& graphics, Gdiplus::PointF cursor, WhipKind kind)
{
    const float direction = cursor.X < 55.0f ? 1.0f : -1.0f;
    const float flex = StyleFor(kind).flex;
    const Curve curl{{{cursor.X + 8.0f * direction, cursor.Y + 13.0f},
        {cursor.X + 20.0f * direction, cursor.Y - flex * 0.65f},
        {cursor.X + 46.0f * direction, cursor.Y - flex * 0.35f},
        {cursor.X + 41.0f * direction, cursor.Y + 6.0f}}};
    DrawCord(graphics, curl, kind, 0.8f, 0.58f);
}

void DrawWhipStrike(Gdiplus::Graphics& graphics, Gdiplus::PointF source, Gdiplus::PointF target,
                    float elapsedMs, WhipKind kind, Intensity intensity)
{
    const auto& style = StyleFor(kind);
    const float opacity = 1.0f - Clamp01((elapsedMs - kWhipImpactMs) / (kWhipEndMs - kWhipImpactMs));
    if (elapsedMs >= 112.0f && elapsedMs < kWhipImpactMs && intensity != Intensity::low) {
        DrawCord(graphics, StrikeCurve(source, target, elapsedMs - 22.0f, style.flex + 9.0f),
            kind, 0.26f, 0.9f, true);
        if (intensity == Intensity::crazy) {
            DrawCord(graphics, StrikeCurve(source, target, elapsedMs - 39.0f, style.flex + 15.0f),
                kind, 0.16f, 0.8f, true);
        }
    }
    DrawCord(graphics, StrikeCurve(source, target, elapsedMs, style.flex), kind, opacity, 1.0f);
    if (elapsedMs >= kWhipImpactMs) {
        const auto saved = graphics.Save();
        graphics.TranslateTransform(target.X, target.Y);
        const int sparks = intensity == Intensity::crazy ? 20 : intensity == Intensity::normal ? 11 : 5;
        DrawBurst(graphics, elapsedMs, sparks, style);
        graphics.Restore(saved);
    }
}
