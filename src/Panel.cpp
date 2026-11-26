#include <windows.h>
#include <initguid.h>

#include "Panel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <numbers>
#include <string_view>
#include <utility>

namespace {

using Gdiplus::Color;
using Gdiplus::Graphics;
using Gdiplus::PointF;
using Gdiplus::RectF;
using Gdiplus::SolidBrush;

constexpr int kListTop = 99;
constexpr int kRowHeight = 89;
constexpr int kListBottom = kListTop + kRowHeight * Panel::visibleRows;
constexpr int kGutter = 14;
const Color kBackground(23, 20, 35);
const Color kText(248, 242, 252);
const Color kMuted(189, 176, 204);
const Color kCoral(255, 177, 151);
const Color kMint(148, 238, 196);
const Color kInk(31, 23, 43);

struct WhipChoice {
    WhipKind kind;
    const wchar_t* label;
    Color accent;
};

const std::array kWhipChoices{
    WhipChoice{WhipKind::vine, L"Vine Whip", Color(198, 245, 122)},
    WhipChoice{WhipKind::rattan, L"Rattan", Color(255, 226, 165)},
    WhipChoice{WhipKind::leather, L"Leather", Color(255, 173, 127)}
};

float DpiScale(HWND window)
{
    const UINT dpi = GetDpiForWindow(window);
    return static_cast<float>(dpi ? dpi : USER_DEFAULT_SCREEN_DPI) / 96.0f;
}

RectF BoostBounds(float clientWidth)
{
    return {clientWidth - kGutter - 97.0f, 22.0f, 97.0f, 24.0f};
}

RectF WhipChoiceBounds(float clientWidth, size_t index)
{
    constexpr float left = 57.0f;
    constexpr float gap = 6.0f;
    const float count = static_cast<float>(kWhipChoices.size());
    const float buttonWidth = (clientWidth - left - kGutter - (count - 1.0f) * gap) / count;
    return {left + static_cast<float>(index) * (buttonWidth + gap), 63.0f, buttonWidth, 25.0f};
}

bool SameProcess(const AppTarget& left, const AppTarget& right)
{
    return left.pid == right.pid && left.created == right.created;
}

void Fill(Graphics& graphics, Color color, RectF bounds)
{
    SolidBrush brush(color);
    graphics.FillRectangle(&brush, bounds);
}

void Circle(Graphics& graphics, Color color, RectF bounds)
{
    SolidBrush brush(color);
    graphics.FillEllipse(&brush, bounds);
}

void RoundBox(Graphics& graphics, RectF rect, float radius, Color color)
{
    const float diameter = radius * 2.0f;
    Gdiplus::GraphicsPath path;
    path.AddArc(rect.X, rect.Y, diameter, diameter, 180.0f, 90.0f);
    path.AddArc(rect.GetRight() - diameter, rect.Y, diameter, diameter, 270.0f, 90.0f);
    path.AddArc(rect.GetRight() - diameter, rect.GetBottom() - diameter, diameter, diameter, 0.0f, 90.0f);
    path.AddArc(rect.X, rect.GetBottom() - diameter, diameter, diameter, 90.0f, 90.0f);
    path.CloseFigure();
    SolidBrush brush(color);
    graphics.FillPath(&brush, &path);
}

void Label(Graphics& graphics, std::wstring_view text, RectF bounds, float size, Color color,
           bool bold = false, bool center = false)
{
    const Gdiplus::Font font(L"Segoe UI", size,
        bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat format(Gdiplus::StringFormatFlagsNoWrap);
    format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    if (center) {
        format.SetAlignment(Gdiplus::StringAlignmentCenter);
    }
    SolidBrush brush(color);
    graphics.DrawString(text.data(), static_cast<int>(text.size()), &font, bounds, &format, &brush);
}

void Line(Graphics& graphics, Color color, float width, PointF start, PointF end)
{
    Gdiplus::Pen pen(color, width);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    graphics.DrawLine(&pen, start, end);
}

void DrawLeaf(Graphics& graphics, PointF base, PointF tip, float curve, Color color)
{
    const float centerX = (base.X + tip.X) * 0.5f;
    const float centerY = (base.Y + tip.Y) * 0.5f;
    Gdiplus::GraphicsPath leaf;
    leaf.AddBezier(base, {base.X, centerY - curve}, {centerX, tip.Y - curve}, tip);
    leaf.AddBezier(tip, {tip.X, centerY + curve}, {centerX, base.Y + curve}, base);
    leaf.CloseFigure();
    SolidBrush fill(color);
    graphics.FillPath(&fill, &leaf);
    Line(graphics, Color(95, 153, 85), 0.9f, base, {centerX, centerY});
}

float MascotLean(float strikeMs)
{
    if (strikeMs < 0.0f || strikeMs >= kWhipEndMs) {
        return 0.0f;
    }
    if (strikeMs < 100.0f) {
        return 5.0f * strikeMs / 100.0f;
    }
    if (strikeMs < kWhipImpactMs) {
        return std::lerp(5.0f, -8.0f, (strikeMs - 100.0f) / (kWhipImpactMs - 100.0f));
    }
    return std::lerp(-8.0f, 0.0f, (strikeMs - kWhipImpactMs) / (kWhipEndMs - kWhipImpactMs));
}

PointF DrawPlantMascot(Graphics& graphics, PointF center, WhipKind kind, bool animated, float strikeMs)
{
    const Color leafGreen(93, 168, 100);
    const Color leafLight(188, 231, 116);
    const Color clay(202, 113, 92);
    const Color clayLight(252, 161, 124);
    const float bob = animated ? 1.4f * std::sin(static_cast<float>(GetTickCount64() % 2100) *
        2.0f * std::numbers::pi_v<float> / 2100.0f) : 0.0f;
    const float lean = MascotLean(strikeMs);
    Circle(graphics, Color(33, 27, 48), {center.X - 24.0f, center.Y + 21.0f, 48.0f, 8.0f});
    center.X += lean;
    center.Y += bob - std::abs(lean) * 0.3f;
    const PointF vineRoot{-11.0f, -30.0f};
    const PointF hand{-24.0f, 4.0f};
    const auto saved = graphics.Save();
    graphics.TranslateTransform(center.X, center.Y);

    Line(graphics, kInk, 7.0f, {-10.0f, 13.0f}, {-13.0f, 23.0f});
    Line(graphics, kInk, 7.0f, {10.0f, 13.0f}, {14.0f, 23.0f});
    Line(graphics, clay, 5.0f, {-11.0f, 14.0f}, {-14.0f, 22.0f});
    Line(graphics, clay, 5.0f, {10.0f, 14.0f}, {14.0f, 22.0f});
    Line(graphics, kInk, 6.0f, {-13.0f, 2.0f}, hand);
    Line(graphics, clayLight, 3.5f, {-13.0f, 2.0f}, hand);
    Line(graphics, kInk, 6.0f, {14.0f, 2.0f}, {20.0f, 9.0f});
    Line(graphics, clayLight, 3.5f, {14.0f, 2.0f}, {20.0f, 9.0f});
    RoundBox(graphics, {-18.0f, -10.0f, 36.0f, 30.0f}, 10.0f, kInk);
    RoundBox(graphics, {-15.0f, -9.0f, 30.0f, 26.0f}, 8.0f, clay);
    RoundBox(graphics, {-18.0f, -14.0f, 36.0f, 10.0f}, 4.0f, clayLight);
    Line(graphics, leafGreen, 3.5f, {1.0f, -12.0f}, vineRoot);
    DrawLeaf(graphics, {-3.0f, -17.0f}, {19.0f, -30.0f}, 5.0f, leafGreen);
    DrawLeaf(graphics, {-5.0f, -21.0f}, {-22.0f, -27.0f}, 3.0f, leafLight);
    Circle(graphics, Color(255, 221, 140), {vineRoot.X - 3.1f, vineRoot.Y - 3.1f, 6.2f, 6.2f});
    Circle(graphics, kInk, {-10.0f, 0.0f, 4.0f, 5.0f});
    Circle(graphics, kInk, {3.0f, 0.0f, 4.0f, 5.0f});
    Circle(graphics, clayLight, {-13.0f, 6.0f, 4.5f, 2.5f});
    Circle(graphics, clayLight, {7.0f, 6.0f, 4.5f, 2.5f});
    Gdiplus::Pen smile(kInk, 1.4f);
    graphics.DrawArc(&smile, -5.0f, 5.0f, 7.0f, 4.0f, 12.0f, 156.0f);
    graphics.Restore(saved);

    const PointF attachment = kind == WhipKind::vine ? vineRoot : hand;
    return {center.X + attachment.X, center.Y + attachment.Y};
}

void DrawWorker(Graphics& graphics, const OpenApp& app, float top, bool boosted,
                bool animated, float strikeMs)
{
    static const std::array accents{
        Color(189, 161, 255), Color(115, 219, 208), Color(252, 166, 145), Color(252, 209, 127)
    };
    const Color accent = accents[(app.target.pid / 4) % accents.size()];
    const double frequency = boosted ? 4.6 : 1.7;
    const double phase = animated ? static_cast<double>(GetTickCount64()) * 0.0062831853 * frequency +
        static_cast<double>(app.target.pid % 23) : 0.0;
    const float motion = static_cast<float>(std::sin(phase));
    const float age = strikeMs - kWhipImpactMs;
    const float jolt = animated && age >= 0.0f && age < 140.0f
        ? -7.0f * std::sin(age / 140.0f * std::numbers::pi_v<float>) : 0.0f;
    const float headY = top + 11.0f + motion * 1.3f + jolt;

    RoundBox(graphics, {21.0f, top + 7.0f, 88.0f, 66.0f}, 12.0f, Color(35, 29, 52));
    Fill(graphics, Color(54, 42, 72), {26.0f, top + 62.0f, 76.0f, 2.0f});
    Line(graphics, Color(107, 90, 131), 3.5f, {33.0f, top + 42.0f}, {33.0f, top + 59.0f});
    Line(graphics, Color(107, 90, 131), 2.6f, {37.0f, top + 57.0f}, {44.0f, top + 67.0f});
    Line(graphics, accent, 12.0f, {48.0f, top + 40.0f + jolt}, {46.0f, top + 53.0f});
    Line(graphics, accent, 4.0f, {48.0f, top + 42.0f + jolt}, {65.0f, top + 51.0f + motion * 3.1f});
    Line(graphics, accent, 4.0f, {53.0f, top + 44.0f + jolt}, {71.0f, top + 51.0f - motion * 3.1f});

    Circle(graphics, kInk, {33.0f, headY - 1.0f, 32.0f, 32.0f});
    Circle(graphics, accent, {35.0f, headY + 1.0f, 28.0f, 28.0f});
    Circle(graphics, Color(254, 247, 239), {38.0f, headY + 4.0f, 22.0f, 22.0f});
    if (app.icon) {
        graphics.DrawImage(app.icon.get(), RectF(39.0f, headY + 5.0f, 20.0f, 20.0f));
    } else {
        Label(graphics, std::wstring_view(app.title).substr(0, 1), {38.0f, headY + 4.0f, 22.0f, 22.0f},
            13.0f, kInk, true, true);
    }

    RoundBox(graphics, {76.0f, top + 32.0f, 23.0f, 16.0f}, 3.0f, Color(110, 91, 151));
    Fill(graphics, kInk, {79.0f, top + 35.0f, 17.0f, 10.0f});
    Fill(graphics, boosted ? kMint : accent, {81.0f, top + 37.0f, 8.0f + motion * 3.0f, 2.0f});
    Fill(graphics, Color(130, 111, 169), {81.0f, top + 41.0f, 11.0f, 1.0f});
    Line(graphics, Color(110, 91, 151), 2.4f, {87.0f, top + 48.0f}, {87.0f, top + 54.0f});
    Line(graphics, Color(233, 215, 244), 2.0f, {59.0f, top + 54.0f}, {73.0f, top + 54.0f});
    Line(graphics, Color(164, 131, 160), 4.0f, {40.0f, top + 57.0f}, {98.0f, top + 57.0f});
}

const wchar_t* StrikeLabel(BoostResult result)
{
    switch (result) {
    case BoostResult::boosted: return L"CHÁT!  +CPU PRIORITY";
    case BoostResult::alreadyBoosted: return L"ALREADY BOOSTED";
    case BoostResult::denied: return L"PRIORITY DENIED";
    case BoostResult::restorePending: return L"RESTORE PENDING";
    case BoostResult::disabled: return L"BOOST OFF";
    default: return L"PRIORITY UNCHANGED";
    }
}

} // namespace

void Panel::MascotClip::Load(const wchar_t* path)
{
    auto gif = std::make_unique<Gdiplus::Image>(path);
    GUID format{};
    if (gif->GetLastStatus() != Gdiplus::Ok || gif->GetRawFormat(&format) != Gdiplus::Ok ||
        format != Gdiplus::ImageFormatGIF || !gif->GetWidth() || !gif->GetHeight()) {
        return;
    }

    const UINT count = std::max(1U, gif->GetFrameCount(&Gdiplus::FrameDimensionTime));
    const UINT propertyBytes = gif->GetPropertyItemSize(PropertyTagFrameDelay);
    const BYTE* delays = nullptr;
    auto storage = std::make_unique<BYTE[]>(propertyBytes);
    if (propertyBytes >= sizeof(Gdiplus::PropertyItem)) {
        auto* property = reinterpret_cast<Gdiplus::PropertyItem*>(storage.get());
        if (gif->GetPropertyItem(PropertyTagFrameDelay, propertyBytes, property) == Gdiplus::Ok &&
            property->type == PropertyTagTypeLong && property->length / sizeof(ULONG) >= count) {
            delays = static_cast<const BYTE*>(property->value);
        }
    }

    frameEnds.reserve(count);
    ULONGLONG elapsed = 0;
    for (UINT frame = 0; frame < count; ++frame) {
        ULONG hundredths = 0;
        if (delays) {
            std::memcpy(&hundredths, delays + static_cast<size_t>(frame) * sizeof(hundredths),
                sizeof(hundredths));
        }
        elapsed += hundredths ? static_cast<ULONGLONG>(hundredths) * 10 : 100;
        frameEnds.push_back(elapsed);
    }
    image = std::move(gif);
}

bool Panel::MascotClip::Draw(Graphics& graphics, RectF bounds, ULONGLONG elapsedMs)
{
    const auto next = std::upper_bound(frameEnds.begin(), frameEnds.end(), elapsedMs);
    const UINT frame = static_cast<UINT>(next - frameEnds.begin());
    if (currentFrame != frame) {
        if (image->SelectActiveFrame(&Gdiplus::FrameDimensionTime, frame) != Gdiplus::Ok) {
            return false;
        }
        currentFrame = frame;
    }
    return graphics.DrawImage(image.get(), bounds) == Gdiplus::Ok;
}

void Panel::LoadMascotSprites()
{
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (!length || length >= executable.size()) {
        return;
    }
    executable.resize(length);
    const auto folder = std::filesystem::path(executable).parent_path();
    idleMascot_.Load((folder / L"mascot-idle.gif").c_str());
    strikeMascot_.Load((folder / L"mascot-strike.gif").c_str());
}

PointF Panel::DrawMascot(Graphics& graphics, PointF center, WhipKind kind, bool animated, float strikeMs)
{
    const bool attacking = animated && strikeMs >= 0.0f;
    const bool useStrikeClip = attacking && strikeMascot_.image;
    auto& clip = useStrikeClip || !idleMascot_.image ? strikeMascot_ : idleMascot_;
    if (clip.image) {
        const ULONGLONG duration = clip.frameEnds.back();
        ULONGLONG elapsed = 0;
        if (useStrikeClip) {
            const auto position = static_cast<ULONGLONG>(static_cast<double>(duration) * strikeMs / kWhipEndMs);
            elapsed = std::min(duration - 1, position);
        } else if (animated && idleMascot_.image) {
            elapsed = GetTickCount64() % duration;
        }

        const float imageWidth = static_cast<float>(clip.image->GetWidth());
        const float imageHeight = static_cast<float>(clip.image->GetHeight());
        const float factor = std::min(62.0f / imageWidth, 62.0f / imageHeight);
        const float drawWidth = imageWidth * factor;
        const float drawHeight = imageHeight * factor;
        const float lean = useStrikeClip ? 0.0f : MascotLean(strikeMs);
        const RectF bounds(center.X + lean - drawWidth / 2.0f, center.Y + 23.0f - drawHeight,
            drawWidth, drawHeight);
        if (clip.Draw(graphics, bounds, elapsed)) {
            return {bounds.X + drawWidth * 0.18f,
                bounds.Y + drawHeight * (kind == WhipKind::vine ? 0.28f : 0.55f)};
        }
    }
    return DrawPlantMascot(graphics, center, kind, animated, strikeMs);
}

const OpenApp* Panel::AppAt(int index) const
{
    return index >= 0 && index < Count() ? &apps_[static_cast<size_t>(index)] : nullptr;
}

void Panel::Refresh(HWND window)
{
    const auto* selected = AppAt(selection_);
    const AppTarget previous = selected ? selected->target : AppTarget{};
    RefreshOpenApps(apps_);
    const auto match = std::ranges::find_if(apps_, [&previous](const OpenApp& app) {
        return SameProcess(app.target, previous);
    });
    selection_ = match != apps_.end() ? static_cast<int>(match - apps_.begin()) :
        std::min(std::max(0, selection_), Count() - 1);
    SetScroll(window, firstRow_);
}

void Panel::SetScroll(HWND window, int first)
{
    firstRow_ = std::clamp(first, 0, std::max(0, Count() - visibleRows));
    SCROLLINFO scroll{};
    scroll.cbSize = sizeof(scroll);
    scroll.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
    scroll.nMax = std::max(0, Count() - 1);
    scroll.nPage = visibleRows;
    scroll.nPos = firstRow_;
    SetScrollInfo(window, SB_VERT, &scroll, TRUE);
    const int end = std::min(Count(), firstRow_ + visibleRows);
    for (int index = firstRow_; index < end; ++index) {
        LoadAppIcon(apps_[static_cast<size_t>(index)]);
    }
    InvalidateRect(window, nullptr, FALSE);
}

void Panel::Scroll(HWND window, int command)
{
    int first = firstRow_;
    switch (command) {
    case SB_LINEUP: --first; break;
    case SB_LINEDOWN: ++first; break;
    case SB_PAGEUP: first -= visibleRows; break;
    case SB_PAGEDOWN: first += visibleRows; break;
    case SB_TOP: first = 0; break;
    case SB_BOTTOM: first = Count(); break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK: {
        SCROLLINFO scroll{};
        scroll.cbSize = sizeof(scroll);
        scroll.fMask = SIF_TRACKPOS;
        if (GetScrollInfo(window, SB_VERT, &scroll)) {
            first = scroll.nTrackPos;
        }
        break;
    }
    default: return;
    }
    SetScroll(window, first);
}

void Panel::Wheel(HWND window, int delta)
{
    wheelRemainder_ += delta;
    const int rows = wheelRemainder_ / WHEEL_DELTA;
    wheelRemainder_ %= WHEEL_DELTA;
    if (rows) {
        SetScroll(window, firstRow_ - rows);
    }
}

void Panel::Select(HWND window, int index)
{
    if (Count() == 0) {
        return;
    }
    selection_ = std::clamp(index, 0, Count() - 1);
    if (selection_ < firstRow_) {
        SetScroll(window, selection_);
    } else if (selection_ >= firstRow_ + visibleRows) {
        SetScroll(window, selection_ - visibleRows + 1);
    } else {
        InvalidateRect(window, nullptr, FALSE);
    }
}

int Panel::HitTest(HWND window, POINT point) const
{
    RECT client{};
    GetClientRect(window, &client);
    const float scale = DpiScale(window);
    const float x = static_cast<float>(point.x) / scale;
    const float y = static_cast<float>(point.y) / scale;
    const float right = static_cast<float>(client.right) / scale - kGutter;
    if (x < kGutter || x >= right || y < kListTop || y >= kListBottom) {
        return -1;
    }
    const int row = static_cast<int>(y - kListTop);
    const int index = firstRow_ + row / kRowHeight;
    return index < Count() && row % kRowHeight < kRowHeight - 9 ? index : -1;
}

bool Panel::HitsBoostSwitch(HWND window, POINT point) const
{
    RECT client{};
    GetClientRect(window, &client);
    const float scale = DpiScale(window);
    const float clientWidth = static_cast<float>(client.right) / scale;
    const float x = static_cast<float>(point.x) / scale;
    const float y = static_cast<float>(point.y) / scale;
    return BoostBounds(clientWidth).Contains(x, y);
}

std::optional<WhipKind> Panel::WhipKindAt(HWND window, POINT point) const
{
    RECT client{};
    GetClientRect(window, &client);
    const float scale = DpiScale(window);
    const float clientWidth = static_cast<float>(client.right) / scale;
    const float x = static_cast<float>(point.x) / scale;
    const float y = static_cast<float>(point.y) / scale;
    for (size_t index = 0; index < kWhipChoices.size(); ++index) {
        if (WhipChoiceBounds(clientWidth, index).Contains(x, y)) {
            return kWhipChoices[index].kind;
        }
    }
    return std::nullopt;
}

void Panel::Paint(HWND window, HDC dc, const PanelSettings& settings, const PanelStrike* strike)
{
    RECT client{};
    GetClientRect(window, &client);
    if (client.right <= 0 || client.bottom <= 0) {
        return;
    }
    if (!buffer_ || buffer_->GetWidth() != static_cast<UINT>(client.right) ||
        buffer_->GetHeight() != static_cast<UINT>(client.bottom)) {
        buffer_ = std::make_unique<Gdiplus::Bitmap>(static_cast<int>(client.right),
            static_cast<int>(client.bottom), PixelFormat32bppPARGB);
    }
    const float scale = DpiScale(window);
    const float w = static_cast<float>(client.right) / scale;
    const bool boostReady = settings.whip && settings.boost;
    const bool animated = settings.whip && settings.animation && !settings.reducedMotion;
    const int hover = cursor_ ? HitTest(window, *cursor_) : -1;
    const auto hoveredWhip = cursor_ ? WhipKindAt(window, *cursor_) : std::nullopt;
    {
        Graphics graphics(buffer_.get());
        graphics.Clear(kBackground);
        graphics.SetPageUnit(Gdiplus::UnitPixel);
        graphics.ScaleTransform(scale, scale);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

        Label(graphics, L"VineWhip", {13.0f, 6.0f, w - 136.0f, 41.0f}, 33.0f, kText, true);
        Label(graphics, settings.whip ? L"Click an app to strike" : L"Whip Mode is paused",
            {14.0f, 44.0f, w - 136.0f, 14.0f}, 11.5f, kMuted);
        const RectF boostButton = BoostBounds(w);
        RoundBox(graphics, boostButton, 11.0f,
            boostReady ? Color(40, 68, 61) : Color(57, 47, 73));
        Label(graphics, boostReady ? L"BOOST ON" : L"BOOST OFF", boostButton,
            10.5f, boostReady ? kMint : kMuted, true, true);
        Label(graphics, L"Whip", {14.0f, 63.0f, 40.0f, 25.0f}, 12.0f, kMuted, true);
        for (size_t index = 0; index < kWhipChoices.size(); ++index) {
            const auto& choice = kWhipChoices[index];
            const auto bounds = WhipChoiceBounds(w, index);
            const bool selected = choice.kind == settings.whipKind;
            const Color fill = selected ? choice.accent :
                hoveredWhip == choice.kind ? Color(67, 51, 88) : Color(44, 36, 61);
            RoundBox(graphics, bounds, 7.0f, fill);
            Label(graphics, choice.label, bounds, 12.0f, selected ? kInk : choice.accent, true, true);
        }

        if (Count() == 0) {
            RoundBox(graphics, {14.0f, static_cast<float>(kListTop), w - 28.0f, 101.0f}, 12.0f,
                Color(44, 36, 61));
            DrawMascot(graphics, {57.0f, 150.0f}, settings.whipKind,
                animated && HasAnimatedIdleMascot(), -1.0f);
            Label(graphics, L"No open apps found", {94.0f, 118.0f, w - 108.0f, 26.0f},
                17.0f, kText, true);
            Label(graphics, L"Open an app and it will appear here.", {94.0f, 148.0f, w - 108.0f, 21.0f},
                13.0f, kMuted);
        }
        const auto clipped = graphics.Save();
        graphics.SetClip(RectF(0.0f, static_cast<float>(kListTop), w,
            static_cast<float>(kListBottom - kListTop)));
        const int end = std::min(Count(), firstRow_ + visibleRows);
        float impactTop = -1.0f;
        for (int index = firstRow_; index < end; ++index) {
            const OpenApp& app = apps_[static_cast<size_t>(index)];
            const float top = static_cast<float>(kListTop + (index - firstRow_) * kRowHeight);
            const bool boosted = app.target.pid == settings.boostedPid && !settings.restorePending;
            const bool restoring = app.target.pid == settings.boostedPid && settings.restorePending;
            const bool hit = strike && SameProcess(strike->target, app.target);
            const bool focused = hover == index || (selection_ == index && GetFocus() == window);
            const bool showResult = hit && strike->result.has_value();
            const Color card = boosted ? Color(38, 65, 58) :
                focused ? Color(67, 51, 88) : Color(44, 36, 61);
            RoundBox(graphics, {14.0f, top, w - 28.0f, 80.0f}, 12.0f, card);
            DrawWorker(graphics, app, top, boosted, animated, hit ? strike->elapsedMs : -1.0f);
            Label(graphics, app.title, {120.0f, top + 21.0f, w - 203.0f, 25.0f}, 15.0f, kText, true);
            const std::wstring status = showResult ? StrikeLabel(*strike->result) :
                restoring ? L"Restore pending" : boosted ? L"Above normal  /  Fast typing" :
                L"Working  /  PID " + std::to_wstring(app.target.pid);
            Label(graphics, status, {120.0f, top + 47.0f, w - 203.0f, 20.0f},
                12.0f, boosted ? kMint : showResult ? kCoral : kMuted, showResult || boosted);
            if (hit) {
                impactTop = top;
            }
        }
        const bool attacking = animated && strike && impactTop >= 0.0f && strike->elapsedMs < kWhipEndMs;
        if (end > firstRow_) {
            const int mascotIndex = std::clamp(selection_, firstRow_, end - 1);
            const float top = attacking ? impactTop : static_cast<float>(kListTop +
                (mascotIndex - firstRow_) * kRowHeight);
            const WhipKind kind = attacking ? strike->whipKind : settings.whipKind;
            const float strikeMs = attacking ? strike->elapsedMs : -1.0f;
            const PointF source = DrawMascot(graphics, {w - 51.0f, top + 43.0f}, kind, animated, strikeMs);
            if (attacking) {
                DrawWhipStrike(graphics, source, {49.0f, top + 27.0f}, strikeMs, kind, settings.intensity);
            }
        }
        if (!attacking && animated && hover >= 0 && cursor_) {
            const PointF point(static_cast<float>(cursor_->x) / scale, static_cast<float>(cursor_->y) / scale);
            DrawWhipPreview(graphics, point, settings.whipKind);
        }
        graphics.Restore(clipped);
        Fill(graphics, Color(65, 53, 82), {14.0f, 371.0f, w - 28.0f, 1.0f});
        const std::wstring count = std::to_wstring(Count()) + L" open apps";
        Label(graphics, count, {14.0f, 380.0f, 120.0f, 26.0f}, 12.0f, kMuted, true);
        Label(graphics, settings.hotkeyRegistered ? L"Ctrl+Alt+B  /  Toggle boost" : L"CPU Boost  /  Tray menu",
            {w - 181.0f, 380.0f, 167.0f, 26.0f}, 11.0f, kMuted, false, true);
    }
    Graphics output(dc);
    output.SetPageUnit(Gdiplus::UnitPixel);
    output.DrawImage(buffer_.get(), 0, 0, static_cast<int>(client.right), static_cast<int>(client.bottom));
}
