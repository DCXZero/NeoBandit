// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "canvas.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "letters.h"

using libretrodroid::Graphics;
using libretrodroid::Picture;

namespace bigscreen {

namespace {

/** The fonts' lines are this much higher than their size, which is what ImGui goes by. */
constexpr float LINE = 1.21f;
constexpr std::string_view DOTS = "\u2026";

static_assert(sizeof(Graphics::Corner) == sizeof(ImDrawVert) && offsetof(Graphics::Corner, u) == offsetof(ImDrawVert, uv) &&
              offsetof(Graphics::Corner, color) == offsetof(ImDrawVert, col) && sizeof(ImDrawIdx) == sizeof(uint16_t));

ImTextureID idOf(const Picture& picture) { return ImTextureID(reinterpret_cast<uintptr_t>(&picture)); }

} // namespace

Canvas::Canvas(const Fonts& fonts) : context(ImGui::CreateContext()) {
    ImGui::SetCurrentContext(context);
    auto& io = ImGui::GetIO();
    io.IniFilename = io.LogFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    const auto add = [&io](std::string_view file, ImFont* to = nullptr) {
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;
        config.MergeMode = to != nullptr;
        config.DstFont = to;
        return io.Fonts->AddFontFromMemoryTTF(const_cast<char*>(file.data()), int(file.size()), 0, &config);
    };
    mediumFont = add(fonts.medium);
    boldFont = add(fonts.bold);
    for (auto* font : {mediumFont, boldFont}) add(fonts.symbols, font);
}

Canvas::~Canvas() {
    forget();
    ImGui::DestroyContext(context);
}

void Canvas::addLetters(std::vector<uint8_t> file) {
    if (file.empty()) return;
    const auto& letters = moreLetters.emplace_back(std::move(file));
    ImGui::SetCurrentContext(context);
    for (auto* each : {mediumFont, boldFont}) {
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;
        config.MergeMode = true;
        config.DstFont = each;
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(letters.data()), int(letters.size()), 0, &config);
    }
}

void Canvas::begin(unsigned width, unsigned height, float least) {
    pixels = std::max({0.1f, std::min(float(width) / 1280, float(height) / 720), std::min({least, float(width) / 600, float(height) / 540})});
    w = float(width) / pixels;
    h = float(height) / pixels;
    ImGui::SetCurrentContext(context);
    auto& io = ImGui::GetIO();
    io.DisplaySize = {float(width), float(height)};
    io.DeltaTime = 1.0f / 60;
    ImGui::NewFrame();
    list = ImGui::GetBackgroundDrawList();
}

void Canvas::end(Graphics& graphics) {
    ImGui::Render();
    updateTextures(graphics);
    const auto* data = ImGui::GetDrawData();
    std::vector<Graphics::MeshPart> parts;
    for (const auto* each : data->CmdLists) {
        parts.clear();
        for (const auto& command : each->CmdBuffer) {
            const int left = std::max(0, int(command.ClipRect.x)), top = std::max(0, int(command.ClipRect.y));
            const int right = std::min(int(data->DisplaySize.x), int(std::ceil(command.ClipRect.z))), bottom = std::min(int(data->DisplaySize.y), int(std::ceil(command.ClipRect.w)));
            const auto* picture = reinterpret_cast<const Picture*>(uintptr_t(command.GetTexID()));
            if (command.ElemCount == 0 || right <= left || bottom <= top || picture == nullptr) continue;
            parts.push_back({picture, command.IdxOffset, command.ElemCount, {left, int(data->DisplaySize.y) - bottom, unsigned(right - left), unsigned(bottom - top)}});
        }
        const Graphics::Mesh mesh {reinterpret_cast<const Graphics::Corner*>(each->VtxBuffer.Data), size_t(each->VtxBuffer.Size), each->IdxBuffer.Data, size_t(each->IdxBuffer.Size)};
        graphics.drawMesh(mesh, parts.data(), parts.size());
    }
}

void Canvas::updateTextures(Graphics& graphics) {
    for (auto* texture : ImGui::GetPlatformIO().Textures) {
        if (texture->Status == ImTextureStatus_WantDestroy && texture->UnusedFrames > 0) {
            textures.erase(texture->UniqueID);
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        } else if (texture->Status == ImTextureStatus_WantCreate || texture->Status == ImTextureStatus_WantUpdates) {
            auto& picture = textures[texture->UniqueID];
            if (!picture) picture = graphics.createPicture(unsigned(texture->Width), unsigned(texture->Height), libretrodroid::PixelFormat::RGBA8, true);
            // White, only as solid as each letter's point is.
            std::vector<uint8_t> bytes(size_t(texture->GetSizeInBytes()));
            const auto* from = static_cast<const uint8_t*>(texture->GetPixels());
            for (size_t i = 0; i < bytes.size(); i += 4) for (size_t part = 0; part < 4; part++) bytes[i + part] = part < 3 ? uint8_t(from[i + part] * from[i + 3] / 255) : from[i + 3];
            picture->upload(bytes.data(), size_t(texture->GetPitch()));
            texture->SetTexID(idOf(*picture));
            texture->SetStatus(ImTextureStatus_OK);
        }
    }
}

void Canvas::forget() {
    ImGui::SetCurrentContext(context);
    for (auto* texture : ImGui::GetPlatformIO().Textures) {
        if (!textures.contains(texture->UniqueID)) continue;
        texture->SetTexID(ImTextureID_Invalid);
        // ImGui asks for them again.
        texture->SetStatus(ImTextureStatus_Destroyed);
    }
    textures.clear();
}

static ImVec2 corner(const Box& box, float scale) { return {box.x * scale, box.y * scale}; }
static ImVec2 otherCorner(const Box& box, float scale) { return {box.right() * scale, box.bottom() * scale}; }

void Canvas::fill(const Box& place, Color color, float round) {
    const auto box = placeOf(place);
    list->AddRectFilled(corner(box, pixels), otherCorner(box, pixels), color, round * pixels);
}

void Canvas::outline(const Box& place, Color color, float round, float thick) {
    const auto box = placeOf(place);
    list->AddRect(corner(box, pixels), otherCorner(box, pixels), color, round * pixels, thick * pixels);
}

void Canvas::across(const Box& box, Color left, float rightOpacity, float round) {
    const int start = list->VtxBuffer.Size;
    fill(box, left, round);
    for (int i = start; i < list->VtxBuffer.Size; i++) {
        auto& each = list->VtxBuffer[i];
        const float along = std::clamp((each.pos.x / pixels - placeOf(box).x) / box.w, 0.0f, 1.0f), part = mirrored ? 1 - along : along;
        each.col = faded(each.col, float(each.col >> 24) / 255 * (1 - part * (1 - rightOpacity)));
    }
}

void Canvas::blend(const Box& box, Color first, Color last, float round) {
    const int start = list->VtxBuffer.Size;
    fill(box, first, round);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(list, start, list->VtxBuffer.Size, corner(placeOf(box), pixels), otherCorner(placeOf(box), pixels), first, last);
}

int Canvas::addPill(const Box& place, Color color) {
    const auto box = placeOf(place);
    const int start = list->VtxBuffer.Size;
    const float round = std::min(box.w, box.h) / 2 * pixels, middle = (box.y + box.h / 2) * pixels;
    list->PathArcTo({box.x * pixels + round, middle}, round, IM_PI / 2, IM_PI * 3 / 2);
    list->PathArcTo({box.right() * pixels - round, middle}, round, -IM_PI / 2, IM_PI / 2);
    list->PathFillConvex(color);
    return start;
}

void Canvas::pill(const Box& box, const Box& colors, Color first, Color last) {
    const int start = addPill(box, first);
    const auto along = placeOf(colors);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(list, start, list->VtxBuffer.Size, {along.x * pixels, 0}, {along.right() * pixels, 0}, first, last);
}

void Canvas::shine(const Box& box, float top, float bottom) {
    for (int i = addPill(box, WHITE); i < list->VtxBuffer.Size; i++) {
        auto& each = list->VtxBuffer[i];
        const float down = std::clamp((each.pos.y / pixels - box.y) / box.h, 0.0f, 1.0f);
        each.col = faded(each.col, top + (bottom - top) * down);
    }
}

void Canvas::background(Color color, Color most, float (*much)(float x, float y)) {
    constexpr int ACROSS = 48, DOWN = 27;
    const ImVec2 point = list->_Data->TexUvWhitePixel;
    list->PrimReserve(ACROSS * DOWN * 6, (ACROSS + 1) * (DOWN + 1));
    const auto first = ImDrawIdx(list->_VtxCurrentIdx);
    for (int row = 0; row <= DOWN; row++) {
        for (int column = 0; column <= ACROSS; column++) {
            const float x = float(column) / ACROSS, y = float(row) / DOWN, part = much(x, y);
            Color mixed = color & 0xff000000;
            for (const int shift : {0, 8, 16}) {
                const float from = float(color >> shift & 0xff), to = float(most >> shift & 0xff);
                mixed |= uint32_t(from + (to - from) * part + 0.5f) << shift;
            }
            list->PrimWriteVtx({x * width() * pixels, y * height() * pixels}, point, mixed);
        }
    }
    for (int row = 0; row < DOWN; row++) {
        for (int column = 0; column < ACROSS; column++) {
            const int corner = first + row * (ACROSS + 1) + column;
            for (const int each : {0, 1, ACROSS + 2, 0, ACROSS + 2, ACROSS + 1}) list->PrimWriteIdx(ImDrawIdx(corner + each));
        }
    }
}

void Canvas::circle(float x, float y, float radius, Color color) { list->AddCircleFilled({placeOf(x, 0) * pixels, y * pixels}, radius * pixels, color); }

std::vector<ImVec2> Canvas::onScreen(const Box& place, float size, const std::vector<Point>& points) const {
    const auto box = placeOf(place);
    std::vector<ImVec2> all;
    all.reserve(points.size());
    for (const auto& point : points) all.emplace_back((box.x + point.x * size) * pixels, (box.y + point.y * size) * pixels);
    return all;
}

void Canvas::shape(const Box& place, float size, const std::vector<Point>& points, Color color) {
    const auto all = onScreen(place, size, points);
    list->AddConcavePolyFilled(all.data(), int(all.size()), color);
}

void Canvas::line(const Box& place, float size, const std::vector<Point>& points, Color color, float thick, bool closed) {
    const auto all = onScreen(place, size, points);
    list->AddPolyline(all.data(), int(all.size()), color, thick * size * pixels, closed ? ImDrawFlags_Closed : 0);
}

void Canvas::picture(const Picture& picture, const Box& place, Color tint, float round) {
    const auto box = placeOf(place);
    list->AddImageRounded(idOf(picture), corner(box, pixels), otherCorner(box, pixels), {0, 0}, {1, 1}, tint, round * pixels);
}

int Canvas::mark() const { return list->VtxBuffer.Size; }

void Canvas::moveSince(int mark, float dx, float dy, float opacity) {
    // Whole pixels, for the letters.
    const ImVec2 by {std::round((mirrored ? -dx : dx) * pixels), std::round(dy * pixels)};
    for (int i = mark; i < list->VtxBuffer.Size; i++) {
        auto& each = list->VtxBuffer[i];
        each.pos.x += by.x;
        each.pos.y += by.y;
        each.col = faded(each.col, opacity);
    }
    // The clips inside this one go with it.
    const auto outer = list->_CmdHeader.ClipRect;
    unsigned first = 0;
    for (auto& command : list->CmdBuffer) {
        const auto indices = std::exchange(first, first + command.ElemCount);
        if (command.ElemCount == 0 || int(list->IdxBuffer[int(indices)] + command.VtxOffset) < mark) continue;
        auto& clip = command.ClipRect;
        if (clip.x > outer.x) clip.x = std::max(outer.x, clip.x + by.x);
        if (clip.y > outer.y) clip.y = std::max(outer.y, clip.y + by.y);
        if (clip.z < outer.z) clip.z = std::min(outer.z, clip.z + by.x);
        if (clip.w < outer.w) clip.w = std::min(outer.w, clip.w + by.y);
    }
}

void Canvas::turnSince(int mark, float x, float y, float degrees) {
    const float angle = degrees * IM_PI / 180, along = std::cos(angle), across = std::sin(angle);
    const ImVec2 middle {placeOf(x, 0) * pixels, y * pixels};
    for (int i = mark; i < list->VtxBuffer.Size; i++) {
        auto& at = list->VtxBuffer[i].pos;
        const ImVec2 from {at.x - middle.x, at.y - middle.y};
        at = {middle.x + from.x * along - from.y * across, middle.y + from.x * across + from.y * along};
    }
}

void Canvas::clip(const Box& box) { list->PushClipRect(corner(placeOf(box), pixels), otherCorner(placeOf(box), pixels), true); }
void Canvas::unclip() { list->PopClipRect(); }

float Canvas::measure(std::string_view text, float size, bool bold) const {
    return font(bold)->CalcTextSizeA(size * pixels * LINE, 1e6f, 0, text.data(), text.data() + text.size()).x / pixels;
}

float Canvas::widthOf(std::string_view text, float size, bool bold) const { return measure(joined(text), size, bold); }

void Canvas::write(float x, float top, std::string_view line, float size, Color color, bool bold) {
    const auto letters = drawingOrder(line);
    list->AddText(font(bold), size * pixels * LINE, {std::round(x * pixels), std::round(top * pixels)}, color, letters.data(), letters.data() + letters.size());
}

float Canvas::text(float x, float middle, std::string_view whole, const Text& how) {
    auto text = joined(whole);
    float wide = measure(text, how.size, how.bold);
    if (wide > how.most) {
        const float room = how.most - measure(DOTS, how.size, how.bold);
        const char* end = text.data();
        font(how.bold)->CalcTextSizeA(how.size * pixels * LINE, std::max(0.0f, room * pixels), 0, text.data(), text.data() + text.size(), &end);
        text.resize(size_t(end - text.data()));
        while (!text.empty() && text.back() == ' ') text.pop_back();
        text += DOTS;
        wide = measure(text, how.size, how.bold);
    }
    if (how.side != Text::Side::Left) x -= how.side == Text::Side::Center ? wide / 2 : wide;
    write(placeOf(x, wide), middle - how.size * LINE / 2, text, how.size, how.color, how.bold);
    return wide;
}

/** For each line of it. Returns how many there are. */
static int eachLine(ImFont* font, float size, std::string_view text, float wide, const std::function<void(std::string_view line, int number)>& does) {
    auto* baked = font->GetFontBaked(size);
    const float scale = size / baked->Size;
    int lines = 0;
    for (size_t at = 0; at < text.size(); lines++) {
        size_t next = at;
        const size_t end = lineEnd(text, at, wide, [&](char32_t letter) { return baked->GetCharAdvance(ImWchar(letter)) * scale; }, next);
        if (does) does(text.substr(at, end - at), lines);
        at = next;
    }
    return std::max(lines, 1);
}

float Canvas::heightOf(std::string_view text, float wide, float size, bool bold) const {
    return float(linesOf(text, wide, size, bold)) * size * LINE;
}

int Canvas::linesOf(std::string_view text, float wide, float size, bool bold) const {
    return eachLine(font(bold), size * pixels * LINE, joined(text), wide * pixels, nullptr);
}

int Canvas::fewLines(float x, float top, float wide, std::string_view text, float size, Color color, bool bold, int most) {
    const auto whole = joined(text);
    const int all = linesOf(text, wide, size, bold), lines = std::min(all, most);
    eachLine(font(bold), size * pixels * LINE, whole, wide * pixels, [&](std::string_view line, int number) {
        if (number >= lines) return;
        // The last one has all the rest, for the dots. The others fit: a rounded width doesn't shorten them.
        const bool cut = number == lines - 1 && all > lines;
        if (cut) line = std::string_view(whole).substr(size_t(line.data() - whole.data()));
        this->text(x, top + (float(number) + 0.5f) * size * LINE, line, {.size = size, .color = color, .bold = bold, .most = cut ? wide : 1e6f});
    });
    return lines;
}

float Canvas::paragraph(float x, float top, float wide, std::string_view text, float size, Color color, bool bold, bool centered) {
    return size * LINE * float(eachLine(font(bold), size * pixels * LINE, joined(text), wide * pixels, [&](std::string_view line, int number) {
        const float used = mirrored || centered ? measure(line, size, bold) : 0;
        write(placeOf(x + (centered ? (wide - used) / 2 : 0), used), top + float(number) * size * LINE, line, size, color, bold);
    }));
}

} // namespace bigscreen
