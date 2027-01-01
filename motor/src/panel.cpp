// SPDX-License-Identifier: MIT
#include "atelie/panel.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "atelie/brush.h"
#include "atelie/image.h"

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Panel.srt.h"

namespace atelie {
static constexpr uint32_t MaxPoints = 1 << 16, MaxIndices = 1 << 17;
static_assert(sizeof(ImDrawIdx) == 2 && sizeof(ImDrawVert) == 20);

static void dress(float letter) {                           // as cores do pincel, para o painel e as telas serem da mesma casa
    const Style of_brush;
    const auto tone = [](Color c, float a) { return ImVec4(c.r, c.g, c.b, a); };
    const Color back = of_brush.background, ink = of_brush.text, lit = of_brush.accent;
    ImGuiStyle& s = ImGui::GetStyle();
    ImGui::StyleColorsDark(&s);
    s.WindowRounding = 6, s.FrameRounding = s.GrabRounding = 3, s.WindowPadding = ImVec2(letter * .7f, letter * .6f), s.ItemSpacing = ImVec2(letter * .5f, letter * .35f);
    auto& c = s.Colors;
    c[ImGuiCol_Text] = tone(ink, 1), c[ImGuiCol_TextDisabled] = tone(ink, .5f), c[ImGuiCol_WindowBg] = tone(back, .93f), c[ImGuiCol_Border] = tone(lit, .35f);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = tone(mix(back, lit, .25f), 1), c[ImGuiCol_CheckMark] = tone(lit, 1), c[ImGuiCol_SliderGrab] = c[ImGuiCol_PlotHistogram] = tone(lit, .6f), c[ImGuiCol_SliderGrabActive] = tone(lit, .9f);
    c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = tone(ink, .10f), c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = tone(ink, .18f), c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonActive] = tone(lit, .45f), c[ImGuiCol_TextSelectedBg] = tone(lit, .5f);
}

bool Panel::open(Renderer* r, const std::string& font, float letter) {
    renderer = r;
    ImGui::SetAllocatorFunctions([](size_t n, void*) { return malloc(n); }, [](void* p, void*) { free(p); });
    context = ImGui::CreateContext(), ImGui::SetCurrentContext(context);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = io.LogFilename = nullptr;              // nada gravado na pasta de quem usa
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    io.SetClipboardTextFn = [](void*, const char* s) { write_clipboard(s); };
    io.GetClipboardTextFn = [](void*) { static std::string kept; kept = read_clipboard(); return kept.c_str(); };
    dress(letter);
    auto file = load_file(font);
    if (file.empty()) return false;
    ImFontConfig fc;
    fc.FontDataOwnedByAtlas = false;
    unsigned char* pixels = nullptr;
    int w = 0, h = 0;
    if (!io.Fonts->AddFontFromMemoryTTF(file.data(), int(file.size()), letter, &fc)) return false;
    io.Fonts->GetTexDataAsAlpha8(&pixels, &w, &h);
    letters = make_texture(renderer, TinyImageFormat_R8_UNORM, uint32_t(w), uint32_t(h), 1, 1, pixels);
    io.Fonts->ClearInputData(), io.Fonts->ClearTexData();
    for (int f = 0; f < FramesInFlight; f++) {
        points[f] = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, size_t(MaxPoints) * sizeof(ImDrawVert), nullptr, true, "pontos do painel");
        indices[f] = make_buffer(DESCRIPTOR_TYPE_INDEX_BUFFER, size_t(MaxIndices) * sizeof(ImDrawIdx), nullptr, true, "índices do painel");
        sizes[f] = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(PanelSizes), nullptr, true, "medidas do painel");
    }
    return true;
}
void Panel::close() {
    if (context) ImGui::DestroyContext(context), context = nullptr;
    release(letters);
    for (int f = 0; f < FramesInFlight; f++) release(points[f]), release(indices[f]), release(sizes[f]);
}
void Panel::add_shaders() {
    ShaderLoadDesc s = {};
    s.mVert.pFileName = "atelie-panel.vert", s.mFrag.pFileName = "atelie-panel.frag", addShader(renderer, &s, &shader);
    DescriptorSetDesc d = SRT_SET_DESC(PanelData, PerFrame, FramesInFlight, 0);
    addDescriptorSet(renderer, &d, &descriptors);
    for (uint32_t f = 0; f < FramesInFlight; f++) {
        DescriptorData q[2] = {};
        q[0].mIndex = SRT_RES_IDX(PanelData, PerFrame, gSizes), q[0].ppBuffers = &sizes[f], q[1].mIndex = SRT_RES_IDX(PanelData, PerFrame, gLetters), q[1].ppTextures = &letters;
        updateDescriptorSet(renderer, f, descriptors, 2, q);
    }
}
void Panel::remove_shaders() {
    if (descriptors) removeDescriptorSet(renderer, descriptors), descriptors = nullptr;
    if (shader) removeShader(renderer, shader), shader = nullptr;
}
void Panel::add_pipelines(TinyImageFormat target_format) {
    VertexLayout l = {};
    vertex_source(l, sizeof(ImDrawVert));
    vertex_field(l, SEMANTIC_TEXCOORD0, TinyImageFormat_R32G32_SFLOAT, 0, 0), vertex_field(l, SEMANTIC_TEXCOORD1, TinyImageFormat_R32G32_SFLOAT, 0, 8), vertex_field(l, SEMANTIC_TEXCOORD2, TinyImageFormat_R8G8B8A8_UNORM, 0, 16);
    RasterizerStateDesc two_sided = {};
    two_sided.mCullMode = CULL_MODE_NONE;
    BlendStateDesc blend = alpha_blend();
    PipelineDesc p = {};
    p.mType = PIPELINE_TYPE_GRAPHICS;
    PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(PanelData, PerFrame), NULL, NULL);
    auto& g = p.mGraphicsDesc;
    g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &target_format, g.mSampleCount = SAMPLE_COUNT_1, g.mDepthStencilFormat = TinyImageFormat_UNDEFINED;
    g.pRasterizerState = &two_sided, g.pBlendState = &blend, g.pShaderProgram = shader, g.pVertexLayout = &l;
    addPipeline(renderer, &p, &pipeline);
}
void Panel::remove_pipelines() { if (pipeline) removePipeline(renderer, pipeline), pipeline = nullptr; }

// ---- o quadro ----
void Panel::read_input(Program& p) {
    static const struct { InputEnum from; ImGuiKey to; } keys[] = {
        {K_TAB, ImGuiKey_Tab}, {K_LEFTARROW, ImGuiKey_LeftArrow}, {K_RIGHTARROW, ImGuiKey_RightArrow}, {K_UPARROW, ImGuiKey_UpArrow}, {K_DOWNARROW, ImGuiKey_DownArrow}, {K_PGUP, ImGuiKey_PageUp}, {K_PGDN, ImGuiKey_PageDown},
        {K_HOME, ImGuiKey_Home}, {K_END, ImGuiKey_End}, {K_DEL, ImGuiKey_Delete}, {K_BACKSPACE, ImGuiKey_Backspace}, {K_SPACE, ImGuiKey_Space}, {K_ENTER, ImGuiKey_Enter}, {K_KP_ENTER, ImGuiKey_KeypadEnter}, {K_ESCAPE, ImGuiKey_Escape},
        {K_A, ImGuiKey_A}, {K_C, ImGuiKey_C}, {K_V, ImGuiKey_V}, {K_X, ImGuiKey_X}, {K_Y, ImGuiKey_Y}, {K_Z, ImGuiKey_Z}};
    ImGuiIO& io = ImGui::GetIO();
    const Keyboard& k = p.keyboard;
    io.AddFocusEvent(k.focused);
    io.AddKeyEvent(ImGuiMod_Ctrl, k.down(K_LCTRL) || k.down(K_RCTRL)), io.AddKeyEvent(ImGuiMod_Shift, k.down(K_LSHIFT) || k.down(K_RSHIFT));
    for (auto& q : keys) io.AddKeyEvent(q.to, k.down(q.from));
    if (p.mouse.captured) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    else io.AddMousePosEvent(Mouse::x(), Mouse::y());
    io.AddMouseButtonEvent(0, !p.mouse.captured && k.down(MOUSE_1)), io.AddMouseButtonEvent(1, !p.mouse.captured && k.down(MOUSE_2));
    if (const float turn = float(k.down(MOUSE_WHEEL_UP)) - float(k.down(MOUSE_WHEEL_DOWN)); turn != 0) io.AddMouseWheelEvent(0, turn);
    for (char32_t c : typed.read()) if (c >= 32 && c != 127) io.AddInputCharacter(unsigned(c));  // o apagar e o colar já vão como teclas
}
bool Panel::begin(Program& p, float seconds) {
    keyboard_taken = mouse_taken = false;
    if (p.keyboard.pressed(key)) visible = !visible;
    if (!visible) return was_visible = false;
    ImGui::SetCurrentContext(context);
    ImGuiIO& io = ImGui::GetIO();
    const bool writing = was_visible && io.WantTextInput;
    if (was_visible && !writing && p.keyboard.pressed(K_ESCAPE)) return keyboard_taken = true, visible = was_visible = false;
    if (!was_visible) typed = {}, io.ClearInputKeys(), average.clear(), frame_ms = 0, p.capture_mouse(false);
    was_visible = true;
    io.DisplaySize = ImVec2(float(p.width()), float(p.height())), io.DeltaTime = std::max(seconds, 1e-4f);
    frame_ms += (double(seconds) * 1000 - frame_ms) * (frame_ms == 0 ? 1 : .05);
    if (p.has_window()) read_input(p);
    ImGui::NewFrame();
    keyboard_taken = writing || io.WantTextInput, mouse_taken = io.WantCaptureMouse;

    const float letter = ImGui::GetFontSize(), wide = letter * 25;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - wide - letter, letter), ImGuiCond_FirstUseEver), ImGui::SetNextWindowSize(ImVec2(wide, 0.f));  // a altura é a do que há dentro
    ImGui::Begin((std::string("Ajustes   ") + (Keyboard::name(key) + 2) + " fecha###painel").c_str(), nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##procurar", "procurar um ajuste", filter.InputBuf, sizeof filter.InputBuf)) filter.Build();
    return true;
}
void Panel::end() {
    if (const std::string all = changed(); !all.empty()) {
        if (ImGui::Button("Copiar o que mudou")) said = write_clipboard(all) ? "copiado" : "a cópia não funcionou; está no terminal", printf("%s", all.c_str()), fflush(stdout);
        ImGui::SameLine(), ImGui::TextDisabled("%s", said.c_str());
    } else said.clear();
    ImGui::End(), ImGui::Render();
}
void Panel::draw(Cmd* cmd, int f) {
    if (!visible) return;
    ImGui::SetCurrentContext(context);
    const ImDrawData* d = ImGui::GetDrawData();
    if (!d || !d->Valid || d->DisplaySize.x <= 0 || d->DisplaySize.y <= 0) return;
    const float w = d->DisplaySize.x, h = d->DisplaySize.y;
    PanelSizes m = {};
    m.screen = float4(w, h, 1 / w, 1 / h), memcpy(sizes[f]->pCpuMappedAddress, &m, sizeof m);
    const uint32_t stride = sizeof(ImDrawVert);
    cmdBindPipeline(cmd, pipeline), cmdBindDescriptorSet(cmd, uint32_t(f), descriptors), cmdBindVertexBuffer(cmd, 1, &points[f], &stride, nullptr), cmdBindIndexBuffer(cmd, indices[f], INDEX_TYPE_UINT16, 0);
    uint32_t point = 0, index = 0;
    for (int n = 0; n < d->CmdListsCount; n++) {
        const ImDrawList& l = *d->CmdLists[n];
        if (point + uint32_t(l.VtxBuffer.Size) > MaxPoints || index + uint32_t(l.IdxBuffer.Size) > MaxIndices) break;  // painel grande demais: o que não cabe não aparece
        memcpy(static_cast<uint8_t*>(points[f]->pCpuMappedAddress) + size_t(point) * sizeof(ImDrawVert), l.VtxBuffer.Data, size_t(l.VtxBuffer.Size) * sizeof(ImDrawVert));
        memcpy(static_cast<ImDrawIdx*>(indices[f]->pCpuMappedAddress) + index, l.IdxBuffer.Data, size_t(l.IdxBuffer.Size) * sizeof(ImDrawIdx));
        for (auto& q : l.CmdBuffer) {
            const float x0 = std::clamp(q.ClipRect.x, 0.f, w), y0 = std::clamp(q.ClipRect.y, 0.f, h), x1 = std::clamp(q.ClipRect.z, 0.f, w), y1 = std::clamp(q.ClipRect.w, 0.f, h);
            if (x1 <= x0 || y1 <= y0 || !q.ElemCount || q.UserCallback) continue;
            cmdSetScissor(cmd, uint32_t(x0), uint32_t(y0), uint32_t(x1 - x0), uint32_t(y1 - y0)), cmdDrawIndexed(cmd, q.ElemCount, index + q.IdxOffset, point + q.VtxOffset);
        }
        point += uint32_t(l.VtxBuffer.Size), index += uint32_t(l.IdxBuffer.Size);
    }
    cmdSetScissor(cmd, 0, 0, uint32_t(w), uint32_t(h));
}

// ---- o que se põe nele ----
void Panel::setting(const char* name, float& value, float from, float to, const char* format) {
    auto s = std::find_if(settings.begin(), settings.end(), [&](const Setting& q) { return q.name == name; });
    if (s == settings.end()) s = settings.insert(settings.end(), {name, value, value});
    s->value = value;
    if (!filter.PassFilter(name)) return;
    const float letter = ImGui::GetFontSize();
    ImGui::PushID(name), ImGui::SetNextItemWidth(letter * 11);
    ImGui::SliderFloat("##valor", &value, from, to, format, ImGuiSliderFlags_AlwaysClamp), ImGui::SameLine(), ImGui::TextUnformatted(name);
    if (value != s->start) {
        ImGui::SameLine(ImGui::GetWindowWidth() - letter * 4);
        if (ImGui::SmallButton("voltar")) value = s->start;
    }
    s->value = value, ImGui::PopID();
}
void Panel::quality(Program& p) {
    for (const Level l : {Level::Phone, Level::Medium, Level::High}) {
        if (l != Level::Phone) ImGui::SameLine();
        if (ImGui::RadioButton(name_of(l), p.quality.level == l)) p.set_level(l);
    }
    const Limits& now = p.quality.pick(p.quality.limits);
    ImGui::Text("até %d quadros por segundo, cena em %.0f%% da tela", now.frames, double(now.scene) * 100), ImGui::Separator();
}
void Panel::times(const GpuClock& clock) {
    const auto& t = clock.times;
    if (average.size() != t.size()) average.assign(t.size(), -1);
    double all = 0;
    for (size_t k = 0; k < t.size(); k++) average[k] = average[k] < 0 ? t[k].ms : average[k] + (t[k].ms - average[k]) * .05, all += average[k];
    const float letter = ImGui::GetFontSize();
    for (size_t k = 0; k < t.size(); k++) {
        char ms[32];
        snprintf(ms, sizeof ms, "%.2f ms", average[k]);
        ImGui::ProgressBar(float(average[k] / std::max(all, 1e-6)), ImVec2(letter * 11, 0.f), ms), ImGui::SameLine(), ImGui::TextUnformatted(t[k].name);
    }
    ImGui::Text("placa de vídeo %.2f ms   quadro %.1f ms, %.0f por segundo", all, frame_ms, 1000 / std::max(frame_ms, 1e-3)), ImGui::Separator();
}
std::string Panel::changed() const {
    std::string all;
    char b[160];
    for (auto& s : settings) if (s.value != s.start) snprintf(b, sizeof b, "%s = %g\n", s.name.c_str(), double(s.value)), all += b;
    return all;
}
}  // namespace atelie
