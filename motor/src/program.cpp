// SPDX-License-Identifier: MIT
#include "atelie/program.h"

#include <chrono>
#include <clocale>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "atelie/image.h"
#include "atelie/gpu.h"

#include "Common_3/Application/Interfaces/IApp.h"
#include "Common_3/OS/Interfaces/IOperatingSystem.h"
#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Resources/ResourceLoader/ThirdParty/OpenSource/tinyimageformat/tinyimageformat_query.h"
#include "Common_3/Utilities/Interfaces/IFileSystem.h"
#include "Common_3/Utilities/Interfaces/ILog.h"
#include "Common_3/Utilities/RingBuffer.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Window.srt.h"

#ifdef __ANDROID__
#include "android.h"
#else
// Do motor, que não os declara nas interfaces.
extern MonitorDesc* gMonitors;
extern uint32_t gMonitorCount;
extern bool gCaptureCursorOnMouseDown;
#endif
extern "C" bool initMemAlloc(const char*);
extern "C" void exitMemAlloc(void);

namespace atelie {
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

class Shell final : public IApp {
public:
    Shell(Program& program, const Options& options) : p(program), o(options) { p.shell = this, mSettings.mWidth = o.width, mSettings.mHeight = o.height; }
    const char* GetName() override { return o.name.c_str(); }

    bool Init() override {
        setlocale(LC_NUMERIC, "C");                         // o GTK liga a língua do sistema, e os números passariam a sair com vírgula
        mSettings.mVSyncEnabled = o.vsync, mSettings.mShowPlatformUI = false;
#ifdef __ANDROID__
        if (!android::has_vulkan()) return p.fail(o.no_gpu);  // antes de abrir a placa: numa antiga, o motor cairia sem dizer nada
#endif
        RendererDesc rd;
        memset(&rd, 0, sizeof rd);
        initGPUConfiguration(rd.pExtendedSettings), initRenderer(GetName(), &rd, &p.renderer);
        if (!p.renderer) return p.fail(o.no_gpu);
        setupGPUConfigurationPlatformParameters(p.renderer, rd.pExtendedSettings);
        QueueDesc qd = {};
        qd.mType = QUEUE_TYPE_GRAPHICS, initQueue(p.renderer, &qd, &p.queue);
        GpuCmdRingDesc cd = {};
        cd.pQueue = p.queue, cd.mPoolCount = FramesInFlight, cd.mCmdPerPoolCount = 1, cd.mAddSyncPrimitives = true;
        initGpuCmdRing(p.renderer, &cd, &ring), initSemaphore(p.renderer, &acquired);
        ResourceLoaderDesc ld = gDefaultResourceLoaderDesc;
        ld.mBufferSize = uint64_t(o.staging_mb) << 20, initResourceLoaderInterface(p.renderer, &ld);
        RootSignatureDesc rs = {};
        INIT_RS_DESC(rs, "default.rootsig", "compute.rootsig");
        initRootSignature(p.renderer, &rs);
        p.window = o.headless ? nullptr : pWindow;
        if (p.window && !o.record.empty()) {
            recording.open(o.record), recording << MomentsHeader;
            if (!recording) return p.fail("Não consegui gravar em " + o.record);
        }
        return p.open();
    }
    void Exit() override {
        waitQueueIdle(p.queue), p.close();
        exitGpuCmdRing(p.renderer, &ring), exitSemaphore(p.renderer, acquired), exitRootSignature(p.renderer), exitResourceLoaderInterface(p.renderer);
        exitQueue(p.renderer, p.queue), exitRenderer(p.renderer), exitGPUConfiguration(), p.renderer = nullptr, p.queue = nullptr;
    }
    bool Load(ReloadDesc* desc) override {
        if (desc->mType & RELOAD_TYPE_SHADER) {
            if (p.window) add_shaders();
            p.add_shaders();
        }
        if (desc->mType & (RELOAD_TYPE_RESIZE | RELOAD_TYPE_RENDERTARGET)) {
            if (p.window) {
                SwapChainDesc sd = {};
                sd.mWindowHandle = pWindow->handle, sd.mPresentQueueCount = 1, sd.ppPresentQueues = &p.queue, sd.mWidth = uint32_t(mSettings.mWidth), sd.mHeight = uint32_t(mSettings.mHeight);
                sd.mImageCount = getRecommendedSwapchainImageCount(p.renderer, &pWindow->handle), sd.mColorSpace = COLOR_SPACE_SDR_LINEAR, sd.mColorFormat = getSupportedSwapchainFormat(p.renderer, &sd, COLOR_SPACE_SDR_LINEAR);
                sd.mEnableVsync = mSettings.mVSyncEnabled, ::addSwapChain(p.renderer, &sd, &swapchain);
                if (!swapchain) return false;
            }
            finished = nullptr, p.add_targets(mSettings.mWidth, mSettings.mHeight);
        }
        if (desc->mType & (RELOAD_TYPE_SHADER | RELOAD_TYPE_RENDERTARGET)) {
            if (swapchain) add_pipeline(swapchain->ppRenderTargets[0]->mFormat);
            p.add_pipelines();
        }
        return true;
    }
    void Unload(ReloadDesc* desc) override {
        waitQueueIdle(p.queue);
        if (desc->mType & (RELOAD_TYPE_SHADER | RELOAD_TYPE_RENDERTARGET)) {
            p.remove_pipelines();
            if (pipeline) removePipeline(p.renderer, pipeline), pipeline = nullptr;
        }
        if (desc->mType & (RELOAD_TYPE_RESIZE | RELOAD_TYPE_RENDERTARGET)) { if (swapchain) removeSwapChain(p.renderer, swapchain), swapchain = nullptr; p.remove_targets(); }
        if (desc->mType & RELOAD_TYPE_SHADER) {
            p.remove_shaders();
            for (auto*& s : shaders) if (s) removeShader(p.renderer, s), s = nullptr;
            if (descriptors) removeDescriptorSet(p.renderer, descriptors), descriptors = nullptr;
        }
    }
    void Update(float dt) override {
        const auto t = Clock::now();
        const float seconds = started ? std::chrono::duration<float>(t - before).count() : dt;  // o motor troca o quadro longo por um curto; o gesto precisa do tempo de verdade
        started = true, before = t, p.spent.loop += double(seconds) * 1000;
        p.keyboard.read(p.native_display(), mSettings.mFocused), p.mouse.read(pWindow, mSettings.mWidth, mSettings.mHeight, p.keyboard.focused);
        const Moment m = moment(seconds);
        if (recording.is_open()) recording << write_moment(m, last) << std::flush, last = m;  // sem guardar para depois: se o jogo cair, a gravação mostra como
        p.actions.read(m), p.update(m.step()), p.spent.update += since(t);
    }
    // O que chegou neste quadro. O mouse com o botão da esquerda, quando não está preso, é um dedo.
    Moment moment(float seconds) const {
        Moment m;
        m.seconds = seconds, m.width = mSettings.mWidth, m.height = mSettings.mHeight, m.lost = !p.keyboard.focused, m.look = {p.mouse.moved_x, p.mouse.moved_y};
        if (const uint32_t i = getActiveMonitorIdx(); i < getMonitorCount()) if (const auto dpi = float(getMonitor(i)->dpi[0]); dpi >= 50 && dpi <= 1000) m.mm = dpi / 25.4f;
        for (int i = 1; i < Keyboard::Count; i++) if (p.keyboard.down(InputEnum(i))) m.held.push_back(InputEnum(i));
        for (const InputEnum a : {GPAD_LX, GPAD_LY, GPAD_RX, GPAD_RY}) if (const float v = Keyboard::axis(a); v != 0) m.sticks.push_back({a, v});
        if (p.keyboard.down(MOUSE_1) && !p.mouse.captured) m.fingers.push_back({-1, Mouse::x(), Mouse::y()});
#ifdef __ANDROID__
        bool taken = false;
        m.fingers = android::take_fingers(taken), m.lost |= taken;
#endif
        return m;
    }
    void Draw() override {
        auto t = Clock::now();
        uint32_t image = 0;
        if (swapchain) acquireNextImage(p.renderer, swapchain, acquired, nullptr, &image);
        GpuCmdRingElement e = getNextGpuCmdRingElement(&ring, true, 1);
        FenceStatus st;
        getFenceStatus(p.renderer, e.pFence, &st);
        if (st == FENCE_STATUS_INCOMPLETE) waitForFences(p.renderer, 1, &e.pFence);
        p.spent.wait += since(t), t = Clock::now();
        // A imagem da janela não pode ser lida de volta: para a foto, pinta-se o mesmo numa cópia.
        RenderTarget* copy = swapchain && !photo.empty() ? make_target(p.renderer, swapchain->ppRenderTargets[0]->mFormat, int(swapchain->ppRenderTargets[0]->mWidth), int(swapchain->ppRenderTargets[0]->mHeight), "cópia da janela") : nullptr;
        resetCmdPool(p.renderer, e.pCmdPool);
        Cmd* cmd = e.pCmds[0];
        beginCmd(cmd), finished = p.draw(cmd, frame);
        if (swapchain && finished) { DescriptorData d = {}; d.mIndex = SRT_RES_IDX(Window, PerFrame, gImage), d.ppTextures = &finished->pTexture, updateDescriptorSet(p.renderer, uint32_t(frame), descriptors, 1, &d); }
        auto show = [&](RenderTarget* where, ResourceState state) {
            transition(cmd, {{where, state, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {where}, LOAD_ACTION_CLEAR);
            if (finished) cmdBindPipeline(cmd, pipeline), cmdBindDescriptorSet(cmd, uint32_t(frame), descriptors), cmdDraw(cmd, 3, 0);
            unbind_targets(cmd), transition(cmd, {{where, RESOURCE_STATE_RENDER_TARGET, state}});
        };
        if (swapchain) show(swapchain->ppRenderTargets[image], RESOURCE_STATE_PRESENT);
        if (copy) show(copy, RESOURCE_STATE_SHADER_RESOURCE);
        endCmd(cmd);
        FlushResourceUpdateDesc fl = {};
        flushResourceUpdates(&fl);
        Semaphore* wait[2] = {fl.pOutSubmittedSemaphore, acquired};
        QueueSubmitDesc q = {};
        q.mCmdCount = 1, q.ppCmds = &cmd, q.mSignalSemaphoreCount = swapchain ? 1 : 0, q.ppSignalSemaphores = &e.pSemaphore, q.mWaitSemaphoreCount = swapchain ? 2 : 1, q.ppWaitSemaphores = wait, q.pSignalFence = e.pFence;
        queueSubmit(p.queue, &q);
        p.spent.draw += since(t), t = Clock::now();
        if (swapchain) {
            QueuePresentDesc d = {};
            d.mIndex = uint8_t(image), d.mWaitSemaphoreCount = 1, d.pSwapChain = swapchain, d.ppWaitSemaphores = &e.pSemaphore, d.mSubmitDone = true;
            queuePresent(p.queue, &d);
        }
        p.spent.present += since(t), p.spent.frames++, frame = (frame + 1) % FramesInFlight;
        if (!copy) return;
        if (!save(copy, photo)) fprintf(stderr, "A foto da janela não saiu: %s\n", photo.c_str());
        photo.clear(), release(p.renderer, copy);
    }

    bool save(RenderTarget* t, const std::string& file) const {
        const auto rgb = t ? read_target(p.renderer, p.queue, t) : std::vector<uint8_t>{};
        const auto png = rgb.empty() ? rgb : encode_png(rgb.data(), int(t->mWidth), int(t->mHeight), 3);
        return !png.empty() && save_file(file, png.data(), png.size());
    }

    // O que o começo do motor faz, sem tela, janela nem teclado.
    int headless(const std::vector<std::string>& requests) {
        if (!initMemAlloc(GetName())) return 1;
        FileSystemInitDesc fd = {};
        fd.pAppName = GetName();
        if (!initFileSystem(&fd)) return 1;
        initLog(GetName(), eERROR);
#ifndef __ANDROID__
        static MonitorDesc monitor = {};
        monitor.monitorRect = monitor.workRect = {0, 0, mSettings.mWidth, mSettings.mHeight}, monitor.dpi[0] = monitor.dpi[1] = 96;
        gMonitors = &monitor, gMonitorCount = 1;
#endif
        ReloadDesc all = {};
        all.mType = RELOAD_TYPE_ALL;
        if (!Init() || !Load(&all)) { fprintf(stderr, "%s\n", pUnsupportedReason ? pUnsupportedReason : "O programa não abriu."); return 1; }
        const int errors = p.check(requests);
        Unload(&all), Exit(), exitLog(), exitMemAlloc(), exitFileSystem();
        return errors;
    }

    Program& p;
    const Options o;
    std::string photo, reason;
    RenderTarget* finished = nullptr;

private:
    // Uma sombra para cada tipo de janela: há a que guarda a cor como vem e a que converte para sRGB por conta própria.
    void add_shaders() {
        for (int i = 0; i < 2; i++) { ShaderLoadDesc s = {}; s.mVert.pFileName = "atelie-window.vert", s.mFrag.pFileName = i ? "atelie-window-srgb.frag" : "atelie-window.frag", addShader(p.renderer, &s, &shaders[i]); }
        DescriptorSetDesc d = SRT_SET_DESC(Window, PerFrame, FramesInFlight, 0);
        addDescriptorSet(p.renderer, &d, &descriptors);
    }
    void add_pipeline(TinyImageFormat window_format) {
        RasterizerStateDesc r = {};
        r.mCullMode = CULL_MODE_NONE;
        PipelineDesc d = {};
        d.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(d, NULL, SRT_LAYOUT_DESC(Window, PerFrame), NULL, NULL);
        auto& g = d.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &window_format, g.mSampleCount = SAMPLE_COUNT_1, g.mDepthStencilFormat = TinyImageFormat_UNDEFINED;
        g.pRasterizerState = &r, g.pShaderProgram = shaders[TinyImageFormat_IsSRGB(window_format) ? 1 : 0];
        addPipeline(p.renderer, &d, &pipeline);
    }
    Shader* shaders[2] = {};
    DescriptorSet* descriptors = nullptr;
    Pipeline* pipeline = nullptr;
    GpuCmdRing ring = {};
    Semaphore* acquired = nullptr;
    SwapChain* swapchain = nullptr;
    int frame = 0;
    std::ofstream recording;
    Clock::time_point before;
    bool started = false;
    Moment last;
};

void Program::render() { shell->Draw(); }
bool Program::replay(const std::string& file) {
    const auto bytes = load_file(file);
    std::vector<Moment> list;
    std::string why;
    if (bytes.empty()) why = "não consegui ler";
    else if (read_moments({bytes.begin(), bytes.end()}, list, why) && list.empty()) why = "não tem nenhum momento";
    for (const Moment& m : list) {
        if (m.width != list[0].width || m.height != list[0].height) { why = "a janela mudou de tamanho no meio da gravação, e isso não se repete"; break; }
        if (m.width != width() || m.height != height()) why = "foi gravado em " + std::to_string(m.width) + "x" + std::to_string(m.height) + ": abra com --tela desse tamanho";
    }
    if (!why.empty()) { fprintf(stderr, "%s: %s\n", file.c_str(), why.c_str()); return false; }
    for (const Moment& m : list) keyboard.repeat(m.held), mouse.moved_x = m.look.x, mouse.moved_y = m.look.y, actions.read(m), update(m.step());
    return true;
}
void Program::quit() { if (window) requestShutdown(); }
void Program::toggle_fullscreen() { if (window) toggleFullscreen(window); }
void Program::capture_mouse(bool on) { if (window) mouse.capture(window, on); else mouse.captured = on; }
std::vector<unsigned char> Program::photo() const { return shell->finished ? read_target(renderer, queue, shell->finished) : std::vector<unsigned char>{}; }
bool Program::save_photo(const std::string& png) const { return shell->save(shell->finished, png); }
void Program::photograph_window(const std::string& png) { shell->photo = png; }
bool Program::fail(const std::string& why) { shell->reason = why, shell->ShowUnsupportedMessage(shell->reason.c_str()); return false; }
int Program::width() const { return shell->mSettings.mWidth; }
int Program::height() const { return shell->mSettings.mHeight; }
#ifdef __ANDROID__
_XDisplay* Program::native_display() const { return nullptr; }
std::filesystem::path program_folder() { return std::filesystem::current_path(); }  // a pasta de dados do jogo
#else
_XDisplay* Program::native_display() const { return window ? window->handle.display : nullptr; }
std::filesystem::path program_folder() { return std::filesystem::canonical("/proc/self/exe").parent_path(); }
#endif
std::vector<std::string> read_options(int argc, char** argv, Options& o) {
    std::vector<std::string> rest;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        int w = 0, h = 0;
        if (a == "--sem-janela") o.headless = true;
        else if (a == "--tela" && i + 1 < argc) { if (sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w > 0 && h > 0 && w <= 16384 && h <= 16384) o.width = w, o.height = h; else fprintf(stderr, "--tela pede LARGURAxALTURA, como 1280x720, até 16384\n"); }
        else if (a == "--gravar" && i + 1 < argc) o.record = std::filesystem::absolute(argv[++i]).string();
        else rest.push_back(a);
    }
    return rest;
}
int run(int argc, char** argv, Program& p, const Options& o, [[maybe_unused]] const std::vector<std::string>& requests) {
    std::filesystem::current_path(program_folder());        // o motor procura as pastas dele a partir daqui
    IApp::argc = argc, IApp::argv = const_cast<const char**>(argv);
#ifdef __ANDROID__
    static Shell shell(p, o);
    return android::run(&shell);                            // no celular não há linha de comando, nem jeito de rodar sem tela
#else
    gCaptureCursorOnMouseDown = false;                      // aqui o clique prende o cursor até o programa soltar, e não só enquanto o botão está apertado
    static Shell shell(p, o);
    return o.headless ? shell.headless(requests) : LinuxMain(argc, argv, &shell);
#endif
}
}  // namespace atelie
