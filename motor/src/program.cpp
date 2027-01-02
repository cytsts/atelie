// SPDX-License-Identifier: MIT
#include "atelie/program.h"

#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <thread>

#include <unistd.h>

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

// Do motor, que não os declara nas interfaces.
extern MonitorDesc* gMonitors;
extern uint32_t gMonitorCount;
extern bool gCaptureCursorOnMouseDown;
extern "C" bool initMemAlloc(const char*);
extern "C" void exitMemAlloc(void);
#ifdef __ANDROID__                                          // lá quem atende a janela é o sistema
static void platformUpdateLastInputState() {}
static bool handleMessages(WindowDesc*) { return false; }
#else
void platformUpdateLastInputState();
bool handleMessages(WindowDesc*);
extern bool (*gMayCloseWindow)();
#endif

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
        RendererDesc rd;
        memset(&rd, 0, sizeof rd);
        initGPUConfiguration(rd.pExtendedSettings), initRenderer(GetName(), &rd, &p.renderer);
        if (!p.renderer) {                                  // só a falta da placa ganha uma caixa na tela: quem abriu o jogo pelo menu não vê o terminal
            p.fail(o.no_gpu);
            if (!o.headless && !getenv("ATELIE_SEM_CAIXA")) ShowUnsupportedMessage(reason.c_str());
            return false;
        }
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
        p.window = o.headless ? nullptr : pWindow, wanted = p.quality.level = o.level.value_or(suggested());
        if (p.window && !o.record.empty()) {
            recording.open(o.record), recording << MomentsHeader;
            if (!recording) return p.fail("Não consegui gravar em " + o.record);
        }
        if (!p.open()) return false;
        const std::string why = p.quality.wrong();
        return why.empty() || p.fail(why);
    }
    void Exit() override {
        waitQueueIdle(p.queue), p.close();
        exitGpuCmdRing(p.renderer, &ring), exitSemaphore(p.renderer, acquired), exitRootSignature(p.renderer), exitResourceLoaderInterface(p.renderer);
        exitQueue(p.renderer, p.queue), exitRenderer(p.renderer), exitGPUConfiguration(), p.renderer = nullptr, p.queue = nullptr;
    }
    // O tamanho e o nível mudam telas, e quem lê uma tela a prende na montagem: as duas se refazem juntas.
    static bool screens(const ReloadDesc* desc) { return desc->mType & (RELOAD_TYPE_RESIZE | RELOAD_TYPE_RENDERTARGET); }
    bool Load(ReloadDesc* desc) override {
        p.quality.level = wanted;
        if (desc->mType & RELOAD_TYPE_SHADER) {
            add_shaders();
            p.add_shaders();
        }
        if (screens(desc)) {
            if (p.window) {
                SwapChainDesc sd = {};
                sd.mWindowHandle = pWindow->handle, sd.mPresentQueueCount = 1, sd.ppPresentQueues = &p.queue, sd.mWidth = uint32_t(mSettings.mWidth), sd.mHeight = uint32_t(mSettings.mHeight);
                sd.mImageCount = getRecommendedSwapchainImageCount(p.renderer, &pWindow->handle), sd.mColorSpace = COLOR_SPACE_SDR_LINEAR, sd.mColorFormat = getSupportedSwapchainFormat(p.renderer, &sd, COLOR_SPACE_SDR_LINEAR);
                sd.mEnableVsync = mSettings.mVSyncEnabled, ::addSwapChain(p.renderer, &sd, &swapchain);
                if (!swapchain) return false;
            }
            finished = nullptr, p.add_targets(p.scene_width(), p.scene_height());
        }
        if (swapchain) pipeline = make_pipeline(shaders[TinyImageFormat_IsSRGB(swapchain->ppRenderTargets[0]->mFormat) ? 1 : 0], swapchain->ppRenderTargets[0]->mFormat);
        enlarge = make_pipeline(shaders[2], Finished), p.add_pipelines();
        return loaded = true;
    }
    void Unload(ReloadDesc* desc) override {
        waitQueueIdle(p.queue), p.remove_pipelines();
        for (auto** q : {&pipeline, &enlarge}) if (*q) removePipeline(p.renderer, *q), *q = nullptr;
        if (screens(desc)) { if (swapchain) removeSwapChain(p.renderer, swapchain), swapchain = nullptr; release(p.renderer, whole), p.remove_targets(); }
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
        p.keyboard.read(pWindow->handle.display, mSettings.mFocused), p.mouse.read(pWindow, mSettings.mWidth, mSettings.mHeight, p.keyboard.focused);
        const Moment m = moment(seconds);
        if (recording.is_open() && !p.off_record) recording << write_moment(m, last) << std::flush, last = m;  // sem guardar para depois: se o jogo cair, a gravação mostra como
        p.actions.read(m), p.update(m.step()), p.spent.update += since(t);
    }
    // O que chegou neste quadro. O mouse com o botão da esquerda, quando não está preso, é um dedo.
    Moment moment(float seconds) const {
        Moment m;
        m.seconds = seconds, m.width = mSettings.mWidth, m.height = mSettings.mHeight, m.lost = !p.keyboard.focused, m.look = {p.mouse.moved_x, p.mouse.moved_y};
        if (const uint32_t i = getActiveMonitorIdx(); i < gMonitorCount && gMonitors[i].dpi[0] >= 50 && gMonitors[i].dpi[0] <= 1000) m.mm = float(gMonitors[i].dpi[0]) / 25.4f;
        for (int i = 1; i < Keyboard::Count; i++) if (p.keyboard.down(InputEnum(i))) m.held.push_back(InputEnum(i));
        for (const InputEnum a : {GPAD_LX, GPAD_LY, GPAD_RX, GPAD_RY}) if (const float v = Keyboard::axis(a); v != 0) m.sticks.push_back({a, v});
        if (p.keyboard.down(MOUSE_1) && !p.mouse.captured) m.fingers.push_back({-1, Mouse::x(), Mouse::y()});
#ifndef __ANDROID__                                        // lá o motor diz o lugar do último dedo, mesmo depois que ele solta
        if (!p.mouse.captured && p.keyboard.focused && (Mouse::x() > 0 || Mouse::y() > 0)) m.cursor = Vec2{Mouse::x(), Mouse::y()};  // antes do primeiro movimento o motor diz 0, 0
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
        const auto bring = [&](RenderTarget* from, Pipeline* how, int step) {  // `from` inteira, na tela que está presa
            const uint32_t set = uint32_t(frame * 2 + step);
            DescriptorData d = {};
            d.mIndex = SRT_RES_IDX(Window, PerFrame, gImage), d.ppTextures = &from->pTexture, updateDescriptorSet(p.renderer, set, descriptors, 1, &d);
            cmdBindPipeline(cmd, how), cmdBindDescriptorSet(cmd, set, descriptors), cmdDraw(cmd, 3, 0);
        };
        if (finished) {                                     // os botões, na imagem do jogo ou, se ela é menor que a tela, na ampliada
            RenderTarget* scene = finished;
            const bool small = int(scene->mWidth) != mSettings.mWidth || int(scene->mHeight) != mSettings.mHeight;
            if (small && !whole) whole = make_target(p.renderer, Finished, mSettings.mWidth, mSettings.mHeight, "tela inteira");
            if (small) finished = whole;
            transition(cmd, {{finished, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {finished}, small ? LOAD_ACTION_DONTCARE : LOAD_ACTION_LOAD);
            if (small) bring(scene, enlarge, 0);
            p.draw_on_top(cmd, frame), unbind_targets(cmd), transition(cmd, {{finished, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        }
        auto show = [&](RenderTarget* where, ResourceState state) {
            transition(cmd, {{where, state, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {where}, LOAD_ACTION_CLEAR);
            if (finished) bring(finished, pipeline, 1);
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
        if (copy) {
            if (!save(copy, photo)) fprintf(stderr, "A foto da janela não saiu: %s\n", photo.c_str());
            photo.clear(), release(p.renderer, copy);
        }
        if (!p.window) return;                              // a prova sem janela anda o mais depressa que puder
        t = Clock::now();                                   // a espera fica no fim: o próximo quadro começa lendo o que acabou de chegar
        std::this_thread::sleep_for(std::chrono::duration<double>(p.quality.rest(std::chrono::duration<double>(t.time_since_epoch()).count())));
        p.spent.rest += since(t);
    }
    bool breathe() {
        const int w = mSettings.mWidth, h = mSettings.mHeight;
        platformUpdateLastInputState();
        if (handleMessages(p.window) && p.may_close()) return requestShutdown(), false;
        before = Clock::now();
        if (w != mSettings.mWidth || h != mSettings.mHeight) {  // o motor só refaria as telas no fim do quadro, e até lá não haveria onde desenhar
            ReloadDesc d = {};
            d.mType = RELOAD_TYPE_RESIZE, Unload(&d), Load(&d), shown = {};
        }
        if (p.window->minimized || !loaded || before - shown < std::chrono::milliseconds(100)) return true;
        Draw(), shown = before = Clock::now();
        return true;
    }
    void change(Level to) {
        if (to == wanted) return;
        wanted = to;
        if (!loaded) { p.quality.level = to; return; }
        ReloadDesc d = {};
        d.mType = RELOAD_TYPE_RENDERTARGET;
        if (p.window) requestReload(&d);
        else Unload(&d), Load(&d);
    }

    void sync(bool on) {
        if (on == mSettings.mVSyncEnabled) return;
        mSettings.mVSyncEnabled = on;
        if (!loaded || !p.window) return;
        ReloadDesc d = {};
        d.mType = RELOAD_TYPE_RENDERTARGET, requestReload(&d);  // a cadeia de imagens da janela se refaz com as telas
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
        static MonitorDesc monitor = {};
        monitor.monitorRect = monitor.workRect = {0, 0, mSettings.mWidth, mSettings.mHeight}, monitor.dpi[0] = monitor.dpi[1] = 96;
        gMonitors = &monitor, gMonitorCount = 1;
        ReloadDesc all = {};
        all.mType = RELOAD_TYPE_ALL;
        if (!Init() || !Load(&all)) { fprintf(stderr, "%s\n", reason.empty() ? "O programa não abriu." : reason.c_str()); return 1; }
        const int errors = p.check(requests);
        Unload(&all), Exit(), exitLog(), exitMemAlloc(), exitFileSystem();
        return errors;
    }

    Program& p;
    const Options o;
    std::string photo, reason;
    RenderTarget* finished = nullptr;

private:
    // Sem medida nenhuma, o que se sabe é o tipo da placa. A escolha é só a primeira: quem joga troca.
    Level suggested() const {
        const auto type = p.renderer->pGpu->mVk.mGpuProperties.properties.deviceType;
        return type == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? Level::High : type == VK_PHYSICAL_DEVICE_TYPE_CPU ? Level::Phone : Level::Medium;
    }
    // Uma sombra para cada tipo de janela, a que guarda a cor como vem e a que converte para sRGB por conta própria; e a que amplia a cena.
    void add_shaders() {
        static const char* const names[] = {"atelie-window.frag", "atelie-window-srgb.frag", "atelie-enlarge.frag"};
        for (int i = 0; i < 3; i++) { ShaderLoadDesc s = {}; s.mVert.pFileName = "atelie-window.vert", s.mFrag.pFileName = names[i], addShader(p.renderer, &s, &shaders[i]); }
        DescriptorSetDesc d = SRT_SET_DESC(Window, PerFrame, FramesInFlight * 2, 0);
        addDescriptorSet(p.renderer, &d, &descriptors);
    }
    Pipeline* make_pipeline(Shader* shader, TinyImageFormat to) {
        RasterizerStateDesc r = {};
        r.mCullMode = CULL_MODE_NONE;
        PipelineDesc d = {};
        d.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(d, NULL, SRT_LAYOUT_DESC(Window, PerFrame), NULL, NULL);
        auto& g = d.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &to, g.mSampleCount = SAMPLE_COUNT_1, g.mDepthStencilFormat = TinyImageFormat_UNDEFINED;
        g.pRasterizerState = &r, g.pShaderProgram = shader;
        Pipeline* made = nullptr;
        return addPipeline(p.renderer, &d, &made), made;
    }
    static constexpr TinyImageFormat Finished = TinyImageFormat_R8G8B8A8_UNORM;
    Shader* shaders[3] = {};
    DescriptorSet* descriptors = nullptr;
    Pipeline *pipeline = nullptr, *enlarge = nullptr;
    RenderTarget* whole = nullptr;                          // a cena ampliada, com os botões; só existe quando ela é menor que a tela
    Level wanted = Level::High;
    bool loaded = false;
    GpuCmdRing ring = {};
    Semaphore* acquired = nullptr;
    SwapChain* swapchain = nullptr;
    int frame = 0;
    std::ofstream recording;
    Clock::time_point before, shown;                        // `shown`: a última vez que se desenhou no meio de um quadro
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
bool Program::breathe() { return !window || shell->breathe(); }
void Program::quit() { if (window) requestShutdown(); }
void Program::toggle_fullscreen() { if (window) toggleFullscreen(window); }
bool Program::fullscreen() const { return window && window->fullScreen; }
void Program::capture_mouse(bool on) { if (window) mouse.capture(window, on); else mouse.captured = on; }
std::vector<unsigned char> Program::photo() const { return shell->finished ? read_target(renderer, queue, shell->finished) : std::vector<unsigned char>{}; }
bool Program::save_photo(const std::string& png) const { return shell->save(shell->finished, png); }
void Program::photograph_window(const std::string& png) { shell->photo = png; }
bool Program::fail(const std::string& why) {
    shell->reason = why;
    if (!shell->o.headless) fprintf(stderr, "%s\n", why.c_str()), fflush(stderr);  // sem janela, quem diz é quem chamou
    return false;
}
int Program::width() const { return shell->mSettings.mWidth; }
int Program::height() const { return shell->mSettings.mHeight; }
int Program::scene_width() const { return std::max(1, int(std::lround(float(width()) * quality.pick(quality.limits).scene))); }
int Program::scene_height() const { return std::max(1, int(std::lround(float(height()) * quality.pick(quality.limits).scene))); }
void Program::set_level(Level l) { shell->change(l); }
void Program::set_vsync(bool on) { shell->sync(on); }
Area Program::safe_area() const {
    const Options& o = shell->o;
    const float w = float(width()), h = float(height()), x = std::min(float(o.cut_left), w / 2 - 1), y = std::min(float(o.cut_top), h / 2 - 1);
    return {x, y, std::max(w / 2, w - float(o.cut_right)) - x, std::max(h / 2, h - float(o.cut_bottom)) - y};  // nunca some: janela pequena com recorte grande ainda tem meio
}

std::filesystem::path program_folder() { return std::filesystem::canonical("/proc/self/exe").parent_path(); }
std::vector<std::string> read_options(int argc, char** argv, Options& o) {
    std::vector<std::string> rest;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        int w = 0, h = 0;
        if (a == "--sem-janela") o.headless = true;
        else if (a == "--tela" && i + 1 < argc) { if (sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w > 0 && h > 0 && w <= 16384 && h <= 16384) o.width = w, o.height = h; else fprintf(stderr, "--tela pede LARGURAxALTURA, como 1280x720, até 16384\n"); }
        else if (a == "--nivel" && i + 1 < argc) { Level l; if (read_level(argv[++i], l)) o.level = l; else fprintf(stderr, "--nivel pede celular, medio ou alto\n"); }
        else if (a == "--recorte" && i + 1 < argc) { int l = 0, t = 0, r = 0, b = 0; if (sscanf(argv[++i], "%d,%d,%d,%d", &l, &t, &r, &b) == 4 && std::min({l, t, r, b}) >= 0 && std::max({l, t, r, b}) <= 16384) o.cut_left = l, o.cut_top = t, o.cut_right = r, o.cut_bottom = b; else fprintf(stderr, "--recorte pede ESQUERDA,CIMA,DIREITA,BAIXO, em pontos, como 90,0,0,40\n"); }
        else if (a == "--gravar" && i + 1 < argc) o.record = std::filesystem::absolute(argv[++i]).string();
        else rest.push_back(a);
    }
    return rest;
}
// Onde o motor escreve. Ao lado do programa, se ali há Logs/ e ela aceita escrita: é o de quem compila e o do jogo descompactado. Senão, na pasta da pessoa,
// com uma parte só deste programa: o caminho dele, com + no lugar de cada barra. Assim dois jogos instalados, que usam o mesmo jogador, não se misturam.
static void choose_written_folders() {
    namespace fs = std::filesystem;
    if (access("Logs", W_OK) == 0) return;
    std::string part;
    for (const char c : program_folder().relative_path().string())
        if (c == '/') part += '+'; else if (c == '+' || c == '%') part += c == '+' ? "%2B" : "%25"; else part += c;
    const char* home = getenv("HOME");
    const auto set = [&](const char* given, const char* usual, const char* name, std::initializer_list<ResourceDirectory> which) {
        const char* base = getenv(given);
        fs::path folder = base && *base == '/' ? fs::path(base) : home && *home == '/' ? fs::path(home) / usual : fs::path();
        if (folder.empty()) return;
        folder = folder / "atelie" / part / name;
        const std::string text = folder.string() + "/";
        std::error_code failed;                             // sem a pasta, o motor abre igual, e só não guarda
        fs::create_directories(folder, failed);
        if (text.size() + 64 < FS_MAX_PATH) for (const ResourceDirectory one : which) fsSetPathForResourceDir(pSystemFileIO, one, text.c_str());  // 64: o nome do arquivo, que o motor junta
    };
    set("XDG_CACHE_HOME", ".cache", "sombras", {RD_PIPELINE_CACHE});  // ainda ninguém guarda; quando guardar, já é ali
    set("XDG_STATE_HOME", ".local/state", "registros", {RD_LOG, RD_DEBUG, RD_SCREENSHOTS});
}
int run(int argc, char** argv, Program& p, const Options& o, const std::vector<std::string>& requests) {
    std::filesystem::current_path(program_folder());        // o motor procura as pastas dele a partir daqui
    choose_written_folders();
    IApp::argc = argc, IApp::argv = const_cast<const char**>(argv);
    gCaptureCursorOnMouseDown = false;                      // aqui o clique prende o cursor até o programa soltar, e não só enquanto o botão está apertado
    static Shell shell(p, o);
    if (o.headless) return shell.headless(requests);
    static Program* asked = nullptr;
    asked = &p, gMayCloseWindow = [] { return asked->may_close(); };
    const int code = LinuxMain(argc, argv, &shell);
    return shell.reason.empty() ? code : 1;                 // com a caixa na tela, o motor volta zero
}
}  // namespace atelie
