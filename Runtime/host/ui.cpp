#include "ui.hpp"
#include <bgfx/embedded_shader.h>
#include <engine/typed.hpp>
#include <bx/math.h>
#include <dear-imgui/imgui_internal.h>
#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <format>
#include <iterator>
// The shaders and letters that come with bgfx, as data.
#include <common/imgui/fs_ocornut_imgui.bin.h>
#include <common/imgui/roboto_regular.ttf.h>
#include <common/imgui/robotomono_regular.ttf.h>
#include <common/imgui/vs_ocornut_imgui.bin.h>
#pragma warning(push, 0)
#pragma warning(disable : 4505)
#define STB_RECT_PACK_IMPLEMENTATION
#include <stb/stb_rect_pack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb/stb_truetype.h>
#pragma warning(pop)
namespace engine::host {
namespace {
const bgfx::EmbeddedShader shaders[]{BGFX_EMBEDDED_SHADER(vs_ocornut_imgui), BGFX_EMBEDDED_SHADER(fs_ocornut_imgui), BGFX_EMBEDDED_SHADER_END()};
constexpr bgfx::ViewId view = 255; // Over all others.
struct {
    bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle picture = BGFX_INVALID_HANDLE, output = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout layout;
    ImFont* mono = nullptr;
    FrameClock clock;
    int32_t wheel = 0;
    ImGuiKey keys[Key::Count]{};
} data;
// The number of the picture in the low half, and whether it blends above it. The highest bit is always there, as 0 means none.
constexpr ImTextureID blends = ImTextureID(1) << 16, valid = ImTextureID(1) << 32;
bgfx::TextureHandle handleOf(ImTextureID id) { return {uint16_t(id & 0xffff)}; }

// From Yave, to_cursor_shape (editor/ImGuiPlatform.cpp), MIT, (c) 2016-2026 Gregoire Angerand. See Docs/Borrowed-code.md.
Cursor cursorOf(ImGuiMouseCursor shape) {
    switch (shape) {
    case ImGuiMouseCursor_None: return Cursor::None;
    case ImGuiMouseCursor_TextInput: return Cursor::Text;
    case ImGuiMouseCursor_ResizeAll: return Cursor::Move;
    case ImGuiMouseCursor_ResizeEW: return Cursor::ResizeWide;
    case ImGuiMouseCursor_ResizeNS: return Cursor::ResizeHigh;
    case ImGuiMouseCursor_ResizeNESW: return Cursor::ResizeRising;
    case ImGuiMouseCursor_ResizeNWSE: return Cursor::ResizeFalling;
    case ImGuiMouseCursor_Hand: return Cursor::Hand;
    case ImGuiMouseCursor_NotAllowed: return Cursor::No;
    default: return Cursor::Arrow;
    }
}
void nameKeys() {
    auto row = [](Key::Enum from, Key::Enum to, ImGuiKey first) {
        for (int k = from; k <= to; k++)
            data.keys[k] = ImGuiKey(first + (k - from));
    };
    row(Key::F1, Key::F12, ImGuiKey_F1), row(Key::NumPad0, Key::NumPad9, ImGuiKey_Keypad0), row(Key::Key0, Key::Key9, ImGuiKey_0), row(Key::KeyA, Key::KeyZ, ImGuiKey_A);
    for (auto [key, to] : std::initializer_list<std::pair<Key::Enum, ImGuiKey>>{
             {Key::Esc, ImGuiKey_Escape}, {Key::Return, ImGuiKey_Enter}, {Key::Tab, ImGuiKey_Tab}, {Key::Space, ImGuiKey_Space}, {Key::Backspace, ImGuiKey_Backspace},
             {Key::Up, ImGuiKey_UpArrow}, {Key::Down, ImGuiKey_DownArrow}, {Key::Left, ImGuiKey_LeftArrow}, {Key::Right, ImGuiKey_RightArrow},
             {Key::Insert, ImGuiKey_Insert}, {Key::Delete, ImGuiKey_Delete}, {Key::Home, ImGuiKey_Home}, {Key::End, ImGuiKey_End}, {Key::PageUp, ImGuiKey_PageUp},
             {Key::PageDown, ImGuiKey_PageDown}, {Key::Print, ImGuiKey_PrintScreen}, {Key::Plus, ImGuiKey_Equal}, {Key::Minus, ImGuiKey_Minus},
             {Key::LeftBracket, ImGuiKey_LeftBracket}, {Key::RightBracket, ImGuiKey_RightBracket}, {Key::Semicolon, ImGuiKey_Semicolon}, {Key::Quote, ImGuiKey_Apostrophe},
             {Key::Comma, ImGuiKey_Comma}, {Key::Period, ImGuiKey_Period}, {Key::Slash, ImGuiKey_Slash}, {Key::Backslash, ImGuiKey_Backslash}, {Key::Tilde, ImGuiKey_GraveAccent},
             {Key::GamepadStart, ImGuiKey_GamepadStart}, {Key::GamepadBack, ImGuiKey_GamepadBack}, {Key::GamepadY, ImGuiKey_GamepadFaceUp}, {Key::GamepadA, ImGuiKey_GamepadFaceDown},
             {Key::GamepadX, ImGuiKey_GamepadFaceLeft}, {Key::GamepadB, ImGuiKey_GamepadFaceRight}, {Key::GamepadUp, ImGuiKey_GamepadDpadUp}, {Key::GamepadDown, ImGuiKey_GamepadDpadDown},
             {Key::GamepadLeft, ImGuiKey_GamepadDpadLeft}, {Key::GamepadRight, ImGuiKey_GamepadDpadRight}, {Key::GamepadShoulderL, ImGuiKey_GamepadL1},
             {Key::GamepadShoulderR, ImGuiKey_GamepadR1}, {Key::GamepadThumbL, ImGuiKey_GamepadL3}, {Key::GamepadThumbR, ImGuiKey_GamepadR3}})
        data.keys[key] = to;
}
// Makes, changes and removes the pictures with the letters.
void follow(ImTextureData& t) {
    auto send = [&](bgfx::TextureHandle to, int x, int y, int w, int h) {
        const auto* bytes = bgfx::alloc(uint32_t(w * h * t.BytesPerPixel));
        for (int row = 0; row < h; row++)
            std::memcpy(bytes->data + size_t(row) * w * t.BytesPerPixel, t.GetPixelsAt(x, y + row), size_t(w) * t.BytesPerPixel);
        bgfx::updateTexture2D(to, 0, 0, uint16_t(x), uint16_t(y), uint16_t(w), uint16_t(h), bytes);
    };
    if (t.Status == ImTextureStatus_WantCreate) {
        const auto made = bgfx::createTexture2D(uint16_t(t.Width), uint16_t(t.Height), false, 1, bgfx::TextureFormat::RGBA8);
        send(made, 0, 0, t.Width, t.Height);
        t.SetTexID(uiPicture(made)), t.SetStatus(ImTextureStatus_OK);
    } else if (t.Status == ImTextureStatus_WantUpdates) {
        for (auto& r : t.Updates)
            send(handleOf(t.GetTexID()), r.x, r.y, r.w, r.h);
        t.SetStatus(ImTextureStatus_OK);
    } else if (t.Status == ImTextureStatus_WantDestroy) {
        bgfx::destroy(handleOf(t.GetTexID()));
        t.SetTexID(ImTextureID_Invalid), t.SetStatus(ImTextureStatus_Destroyed);
    }
}
void finishSum() { // The user leaves a number field with a sum such as 2*1.5 in it: it gets the result.
    auto& g = *ImGui::GetCurrentContext();
    auto* state = g.TempInputId && g.ActiveId == g.TempInputId ? ImGui::GetInputTextState(g.TempInputId) : nullptr;
    const bool leaves = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) || ImGui::IsKeyPressed(ImGuiKey_Tab, false) ||
                        (ImGui::IsMouseClicked(0) && g.HoveredIdPreviousFrame != g.TempInputId);
    if (!state || !leaves)
        return;
    const std::string_view text(state->TextA.Data, size_t(state->TextLen));
    float plain;
    if (const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), plain); problem == std::errc{} && end == text.data() + text.size())
        return;
    if (const auto result = calculate(text)) {
        const auto number = std::format("{:.10g}", *result); // The field has room for 31 letters.
        std::memcpy(state->TextA.Data, number.c_str(), number.size() + 1);
        state->TextLen = int(number.size()), state->CursorClamp();
    }
}
void draw(const ImDrawData& d) {
    if (d.Textures)
        for (auto* t : *d.Textures)
            follow(*t);
    const float w = d.DisplaySize.x, h = d.DisplaySize.y;
    if (w <= 0 || h <= 0)
        return;
    float flat[16];
    bx::mtxOrtho(flat, 0, w, h, 0, 0, 1000, 0, bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewName(view, "ImGui");
    bgfx::setViewMode(view, bgfx::ViewMode::Sequential);
    bgfx::setViewTransform(view, nullptr, flat);
    bgfx::setViewRect(view, 0, 0, uint16_t(w), uint16_t(h));
    const float plain[4]{}; // The shader can also write for HDR screens.
    bgfx::setFrameUniform(data.output, plain);
    for (auto* list : d.CmdLists) {
        const auto corners = uint32_t(list->VtxBuffer.Size), indices = uint32_t(list->IdxBuffer.Size);
        bgfx::TransientVertexBuffer points;
        bgfx::TransientIndexBuffer order;
        if (!corners || !indices)
            continue;
        if (!bgfx::allocTransientBuffers(&points, data.layout, corners, &order, indices, sizeof(ImDrawIdx) == 4))
            break; // Too much for one picture.
        std::memcpy(points.data, list->VtxBuffer.Data, corners * sizeof(ImDrawVert));
        std::memcpy(order.data, list->IdxBuffer.Data, indices * sizeof(ImDrawIdx));
        for (auto& c : list->CmdBuffer) {
            if (c.UserCallback) {
                c.UserCallback(list, &c);
                continue;
            }
            const float left = std::max(c.ClipRect.x, 0.f), top = std::max(c.ClipRect.y, 0.f), right = std::min(c.ClipRect.z, w), bottom = std::min(c.ClipRect.w, h);
            if (!c.ElemCount || right <= left || bottom <= top)
                continue;
            const auto id = c.GetTexID();
            bgfx::setScissor(uint16_t(left), uint16_t(top), uint16_t(uint16_t(right) - uint16_t(left)), uint16_t(uint16_t(bottom) - uint16_t(top)));
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA |
                           (id & blends ? BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA, BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA) : 0));
            bgfx::setTexture(0, data.picture, handleOf(id));
            bgfx::setVertexBuffer(0, &points, c.VtxOffset, corners - c.VtxOffset);
            bgfx::setIndexBuffer(&order, c.IdxOffset, c.ElemCount);
            bgfx::submit(view, data.program);
        }
    }
}
} // namespace

ImTextureID uiPicture(bgfx::TextureHandle picture, bool blend) { return valid | (blend ? blends : 0) | picture.idx; }
ImFont* uiMono() { return data.mono; }
void uiCreate(float size) {
    IMGUI_CHECKVERSION();
    // The settings of bgfx for ImGui take its own away.
    ImGui::SetAllocatorFunctions([](size_t size, void*) { return std::malloc(size); }, [](void* p, void*) { std::free(p); });
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors | ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard;
    if (fixedStep() <= 0) { // A test leaves the clipboard of the user alone, and copies only inside the program.
        auto& platform = ImGui::GetPlatformIO();
        platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) { copyText(text); };
        platform.Platform_GetClipboardTextFn = [](ImGuiContext*) {
            static std::string text;
            return (text = copiedText()).c_str();
        };
    }
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FrameRounding = 4, ImGui::GetStyle().WindowBorderSize = 0;
    nameKeys();
    const auto api = bgfx::getRendererType();
    data.program = bgfx::createProgram(bgfx::createEmbeddedShader(shaders, api, "vs_ocornut_imgui"), bgfx::createEmbeddedShader(shaders, api, "fs_ocornut_imgui"), true);
    data.picture = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);
    data.output = bgfx::createUniform("u_imguiOutput", bgfx::UniformFreq::Frame, bgfx::UniformType::Vec4);
    data.layout.begin().add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float).add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true).end();
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(s_robotoRegularTtf), sizeof(s_robotoRegularTtf), size, &config);
    data.mono = io.Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(s_robotoMonoRegularTtf), sizeof(s_robotoMonoRegularTtf), size - 3, &config);
    ImGuizmo::Create();
    ImGui::InitDockContext();
    data.clock.reset();
}
void uiDestroy() {
    ImGuizmo::Destroy();
    for (auto* t : ImGui::GetPlatformIO().Textures)
        if (t->RefCount == 1 && t->GetTexID() != ImTextureID_Invalid) {
            t->SetStatus(ImTextureStatus_WantDestroy);
            follow(*t);
        }
    ImGui::ShutdownDockContext();
    ImGui::DestroyContext();
    bgfx::destroy(data.picture), bgfx::destroy(data.output), bgfx::destroy(data.program);
}
void uiBegin(const MouseState& mouse, uint32_t width, uint32_t height) {
    auto& io = ImGui::GetIO();
    io.DisplaySize = {float(width), float(height)};
    data.clock.frame();
    io.DeltaTime = std::max(float(data.clock.delta()), 1e-6f); // ImGui wants more than 0.
    io.AddMousePosEvent(float(mouse.x), float(mouse.y));
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, mouse.buttons[MouseButton::Left] != 0);
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, mouse.buttons[MouseButton::Right] != 0);
    io.AddMouseButtonEvent(ImGuiMouseButton_Middle, mouse.buttons[MouseButton::Middle] != 0);
    io.AddMouseWheelEvent(0, float(mouse.wheel - std::exchange(data.wheel, mouse.wheel)));
    const int held = modifiers();
    io.AddKeyEvent(ImGuiMod_Shift, held & (Modifier::LeftShift | Modifier::RightShift));
    io.AddKeyEvent(ImGuiMod_Ctrl, held & (Modifier::LeftCtrl | Modifier::RightCtrl));
    io.AddKeyEvent(ImGuiMod_Alt, held & (Modifier::LeftAlt | Modifier::RightAlt));
    io.AddKeyEvent(ImGuiMod_Super, held & (Modifier::LeftMeta | Modifier::RightMeta));
    auto stick = [](int key) { // ImGui goes through a menu with the D-pad only, so the left stick is one too.
        for (auto [dpad, axis, way] : {std::tuple{Key::GamepadUp, GamepadAxis::LeftY, -1}, {Key::GamepadDown, GamepadAxis::LeftY, 1}, {Key::GamepadLeft, GamepadAxis::LeftX, -1}, {Key::GamepadRight, GamepadAxis::LeftX, 1}})
            for (int pad = 0; key == dpad && pad < 4; pad++)
                if (padAxis(pad, axis) * way > 16000)
                    return true;
        return false;
    };
    for (int k = 1; k < Key::Count; k++)
        io.AddKeyEvent(data.keys[k], keyDown(Key::Enum(k)) || stick(k));
    while (auto* letter = nextLetter()) {
        unsigned code = 0;
        ImTextCharFromUtf8(&code, reinterpret_cast<const char*>(letter), reinterpret_cast<const char*>(letter) + 4);
        io.AddInputCharacter(code);
    }
    ImGui::NewFrame();
    finishSum();
    ImGuizmo::BeginFrame();
}
void uiEnd() {
    showCursor(cursorOf(ImGui::GetMouseCursor()));
    ImGui::Render();
    draw(*ImGui::GetDrawData());
}
} // namespace engine::host
