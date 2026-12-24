// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "canvas.h"

#include <algorithm>
#include <cmath>

#include <imgui.h>
#include <imgui_internal.h>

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
    const auto add = [&io](std::string_view file) {
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;
        return io.Fonts->AddFontFromMemoryTTF(const_cast<char*>(file.data()), int(file.size()), 0, &config);
    };
    mediumFont = add(fonts.medium);
    boldFont = add(fonts.bold);
}

Canvas::~Canvas() {
    forget();
    ImGui::DestroyContext(context);
}

void Canvas::addLetters(std::vector<uint8_t> file) {
    if (file.empty() || !moreLetters.empty()) return;
    moreLetters = std::move(file);
    ImGui::SetCurrentContext(context);
    for (auto* each : {mediumFont, boldFont}) {
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;
        config.MergeMode = true;
        config.DstFont = each;
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(moreLetters.data(), int(moreLetters.size()), 0, &config);
    }
}

void Canvas::begin(unsigned width, unsigned height) {
    pixels = std::max(0.1f, std::min(float(width) / 1280, float(height) / 720));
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

void Canvas::fill(const Box& box, Color color, float round) { list->AddRectFilled(corner(box, pixels), otherCorner(box, pixels), color, round * pixels); }

void Canvas::outline(const Box& box, Color color, float round, float thick) {
    list->AddRect(corner(box, pixels), otherCorner(box, pixels), color, round * pixels, thick * pixels);
}

void Canvas::across(const Box& box, Color left, float rightOpacity, float round) {
    const int start = list->VtxBuffer.Size;
    fill(box, left, round);
    for (int i = start; i < list->VtxBuffer.Size; i++) {
        auto& each = list->VtxBuffer[i];
        const float part = std::clamp((each.pos.x / pixels - box.x) / box.w, 0.0f, 1.0f);
        each.col = faded(each.col, float(each.col >> 24) / 255 * (1 - part * (1 - rightOpacity)));
    }
}

void Canvas::blend(const Box& box, Color first, Color last, float round) {
    const int start = list->VtxBuffer.Size;
    fill(box, first, round);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(list, start, list->VtxBuffer.Size, corner(box, pixels), otherCorner(box, pixels), first, last);
}

void Canvas::glow(float x, float y, float wide, float high, Color color) {
    constexpr int PARTS = 64;
    const ImVec2 point = list->_Data->TexUvWhitePixel;
    list->PrimReserve(PARTS * 3, PARTS + 1);
    const auto first = ImDrawIdx(list->_VtxCurrentIdx);
    list->PrimWriteVtx({x * pixels, y * pixels}, point, color);
    for (int i = 0; i < PARTS; i++) {
        const float turn = float(i) / PARTS * 6.2831853f;
        list->PrimWriteVtx({(x + std::cos(turn) * wide) * pixels, (y + std::sin(turn) * high) * pixels}, point, faded(color, 0));
    }
    for (int i = 0; i < PARTS; i++) {
        list->PrimWriteIdx(first);
        list->PrimWriteIdx(ImDrawIdx(first + 1 + i));
        list->PrimWriteIdx(ImDrawIdx(first + 1 + (i + 1) % PARTS));
    }
}

void Canvas::circle(float x, float y, float radius, Color color) { list->AddCircleFilled({x * pixels, y * pixels}, radius * pixels, color); }

void Canvas::picture(const Picture& picture, const Box& box, Color tint, float round) {
    list->AddImageRounded(idOf(picture), corner(box, pixels), otherCorner(box, pixels), {0, 0}, {1, 1}, tint, round * pixels);
}

void Canvas::clip(const Box& box) { list->PushClipRect(corner(box, pixels), otherCorner(box, pixels), true); }
void Canvas::unclip() { list->PopClipRect(); }

float Canvas::widthOf(std::string_view text, float size, bool bold) const {
    return font(bold)->CalcTextSizeA(size * pixels * LINE, 1e6f, 0, text.data(), text.data() + text.size()).x / pixels;
}

float Canvas::text(float x, float middle, std::string_view text, const Text& how) {
    float wide = widthOf(text, how.size, how.bold);
    std::string cut;
    if (wide > how.most) {
        const float room = how.most - widthOf(DOTS, how.size, how.bold);
        const char* end = text.data();
        font(how.bold)->CalcTextSizeA(how.size * pixels * LINE, std::max(0.0f, room * pixels), 0, text.data(), text.data() + text.size(), &end);
        cut = std::string(text.data(), end);
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        cut += DOTS;
        text = cut;
        wide = widthOf(text, how.size, how.bold);
    }
    if (how.side != Text::Side::Left) x -= how.side == Text::Side::Center ? wide / 2 : wide;
    list->AddText(font(how.bold), how.size * pixels * LINE, {std::round(x * pixels), std::round((middle - how.size * LINE / 2) * pixels)}, how.color, text.data(), text.data() + text.size());
    return wide;
}

float Canvas::heightOf(std::string_view text, float wide, float size, bool bold) const {
    return font(bold)->CalcTextSizeA(size * pixels * LINE, 1e6f, wide * pixels, text.data(), text.data() + text.size()).y / pixels;
}

float Canvas::paragraph(float x, float top, float wide, std::string_view text, float size, Color color, bool bold) {
    list->AddText(font(bold), size * pixels * LINE, {std::round(x * pixels), std::round(top * pixels)}, color, text.data(), text.data() + text.size(), wide * pixels);
    return heightOf(text, wide, size, bold);
}

} // namespace bigscreen
