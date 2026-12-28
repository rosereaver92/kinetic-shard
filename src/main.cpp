#include "game.hpp"
#include <shellapi.h>
#include <chrono>
#include <numeric>

namespace ks {
namespace {
struct Mode {
    Settings settings{};
    bool test = false, grab = false, layers = false, windowed = false, noSound = false, latency = false,
         presentTest = false;
    bool film = false, tape = false, practice = false, fullDisplay = false;
    int length = 90, warmup = 30, seconds = 0;
    string name = "ronin", tag = "session";

    Mode() {
        bool fixedQueue = false;
        int argc = 0;
        auto args = CommandLineToArgvW(GetCommandLine(), &argc);
        for (int i = 1; i < argc; ++i) {
            string a = narrow(args[i]);
            auto next = [&]() {
                if (i + 1 >= argc)
                    throw std::runtime_error("Missing option value");
                return narrow(args[++i]);
            };
            if (a == "--fg")
                settings.fg = true;
            else if (a == "--strict-413")
                settings.fg = settings.strict = true;
            else if (a == "--strict-dxr12")
                settings.strictDxr = true;
            else if (a == "--fsr3")
                settings.force3 = true;
            else if (a == "--debug")
                settings.debug = true;
            else if (a == "--no-rt")
                settings.rt = false;
            else if (a == "--no-ser")
                settings.ser = false;
            else if (a == "--inline-skin") {
                settings.asyncSkin = false;
                fixedQueue = true;
            } else if (a == "--async-skin") {
                settings.asyncSkin = true;
                fixedQueue = true;
            } else if (a == "--adaptive")
                settings.adaptive = true;
            else if (a == "--no-al")
                settings.antiLag = false;
            else if (a == "--vsync")
                settings.vsync = true;
            else if (a == "--window")
                windowed = true;
            else if (a == "--present-test")
                presentTest = true;
            else if (a == "--display-test")
                fullDisplay = true;
            else if (a == "--seconds")
                seconds = std::clamp(std::stoi(next()), 1, 300);
            else if (a == "--silent")
                noSound = true;
            else if (a == "--latency")
                latency = true;
            else if (a == "--drill")
                practice = true;
            else if (a == "--1080") {
                settings.width = 1920;
                settings.height = 1080;
            } else if (a == "--rt-div")
                settings.rtDiv = std::clamp(std::stoi(next()), 1, 6);
            else if (a == "--frames")
                length = std::clamp(std::stoi(next()), 1, 300000);
            else if (a == "--warmup")
                warmup = std::max(0, std::stoi(next()));
            else if (a == "--tag")
                tag = next();
            else if (a == "--test") {
                test = true;
                name = next();
            } else if (a == "--capture")
                grab = true;
            else if (a == "--inspect")
                layers = grab = true;
            else if (a == "--tape")
                tape = true;
            else
                throw std::runtime_error("Unknown option: " + a);
        }
        LocalFree(args);
        if (settings.adaptive && fixedQueue)
            throw std::runtime_error("Choose adaptive or fixed queues");
        if (!fixedQueue && !test && !settings.fg)
            settings.adaptive = true;
        if (presentTest && !test)
            throw std::runtime_error("--present-test requires --test");
        if (fullDisplay && (!test || name != "bench" || presentTest || windowed || grab))
            throw std::runtime_error(
                "Use --display-test with --test bench and no capture or window options");
        if (seconds && !(test && name == "bench"))
            throw std::runtime_error("--seconds requires --test bench");
        if (presentTest && seconds > 11)
            throw std::runtime_error("Small presentation traces are limited to 11 seconds");
        if (presentTest && !seconds)
            seconds = 11;
        if (fullDisplay && !seconds)
            seconds = 120;
        if (practice && test)
            throw std::runtime_error("Use --test drill to capture a scripted parry drill");
        constexpr std::string_view scenarios[] = {"title", "help",  "first", "ronin", "mantis",
                                                  "heavy", "guard", "parry", "draw",  "sheath",
                                                  "flick", "bench", "film",  "drill"};
        if (test && std::ranges::find(scenarios, name) == std::end(scenarios))
            throw std::runtime_error("Unknown test scene");
        film = test && name == "film";
        if (film) {
            if (settings.fg || grab || presentTest ||
                GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) != FILE_TYPE_PIPE)
                throw std::runtime_error("Run tools/Record-Duel.ps1 to record a game-only video");
            settings.width = 1920;
            settings.height = 1080;
            tape = true;
            length = 1560;
        }
        if (tape && !film && !(test && name == "bench"))
            throw std::runtime_error("--tape is for scripted duels only");
        if (settings.strict && settings.force3)
            throw std::runtime_error("Cannot force FSR 3 and require FSR 4.1.3");
        if (settings.strictDxr && !settings.rt)
            throw std::runtime_error("Cannot disable RT and require tier 1.2");
        if (tag.empty() || tag.size() > 64 ||
            !std::ranges::all_of(tag, [](unsigned char c) { return isalnum(c) || c == '-' || c == '_'; }))
            throw std::runtime_error("Use an alphanumeric run tag");
    }
};

using Clock = std::chrono::steady_clock;

void report(Render& gpu, const Mode& mode, const string& prefix, std::ostream& log) {
    if (gpu.results.empty())
        return;
    std::ofstream out(prefix + ".csv");
    if (!out)
        throw std::runtime_error("Cannot write timestamp log");
    out << "frame,host_interval_ms,gpu_ms,static_ms,actors_tlas_wait_ms,particles_ms,dxr_ms,shade_bloom_ms,"
           "upscale_ms,hud_ms,fg_prepare_ms,final_ms,";
    if (mode.settings.adaptive)
        out << "skin_task_ms,refit_task_ms,async_skin\n";
    else
        out << (mode.settings.asyncSkin ? "skin_async_ms,refit_async_ms\n"
                                        : "skin_inline_ms,refit_inline_ms\n");
    out << std::fixed << std::setprecision(6);
    vector<double> frames;
    for (const auto& row : gpu.results) {
        out << row.id << ',' << row.host << ',' << row.gpu;
        for (auto v : row.pass)
            out << ',' << v;
        out << ',' << row.skin << ',' << row.refit;
        if (mode.settings.adaptive)
            out << ',' << int(row.usedCompute);
        out << '\n';
        if (row.id >= uint64_t(mode.warmup))
            frames.push_back(row.gpu);
    }
    if (frames.empty())
        return;
    std::ranges::sort(frames);
    auto q = [&](double f) { return frames[size_t(std::ceil(f * frames.size())) - 1]; };
    log << std::fixed << std::setprecision(3) << "GPU timestamp span (ms), n=" << frames.size()
        << " p50=" << q(.5) << " p95=" << q(.95) << " p99=" << q(.99) << "\n";
}

void run(Mode& mode, std::ostream& log, const string& prefix) {
    Game game;
    game.hidden = mode.test;
    game.view.title = true;
    std::ofstream tape;
    if (mode.tape) {
        tape.open(prefix + "-actions.csv");
        if (!tape)
            throw std::runtime_error("Cannot write scripted replay");
        game.startTape(tape);
    }
    game.overlay.latency = mode.latency;
    auto h = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = h;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"KineticShard.Duel";
    if (!RegisterClassExW(&wc))
        throw std::runtime_error("Window registration failed");
    bool window = mode.windowed || (mode.test && !mode.fullDisplay);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int w = window ? std::min(sw * 3 / 4, 1920) : sw, ht = window ? w * 9 / 16 : sh;
    DWORD style = window ? (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX) : WS_POPUP;
    if (mode.presentTest) {
        w = std::min(960, sw / 3);
        ht = w * 9 / 16;
    }
    RECT rect{0, 0, w, ht};
    AdjustWindowRect(&rect, style, FALSE);
    auto hwnd = CreateWindowExW(
        mode.presentTest ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0, wc.lpszClassName,
        mode.presentTest ? L"KINETIC SHARD   /   Frame pacing check" : L"KINETIC SHARD", style,
        mode.presentTest ? sw - w - 54 : (sw - w) / 2, mode.presentTest ? 52 : (sh - ht) / 2,
        rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, h, &game);
    if (!hwnd)
        throw std::runtime_error("Cannot create the DirectX host window");
    game.window = hwnd;
    log << "KINETIC SHARD / " << mode.tag << " / " << (mode.test ? mode.name : "interactive") << "\n";
    log << "Desktop " << sw << "x" << sh << ". "
        << (mode.presentTest   ? "Non-activating validation"
            : mode.fullDisplay ? "Borderless benchmark"
            : mode.test        ? "Hidden validation"
                               : "Play")
        << " window " << w << "x" << ht << ".\n";
    if (mode.seconds)
        log << "Measurement limit " << mode.seconds << " seconds or " << mode.length << " base frames.\n";
    Scene scene;
    Hud ui;
    Render gpu;
    gpu.start(hwnd, scene, ui, mode.settings, log);
    if (mode.test && mode.settings.fg) {
        for (auto* timer : {&gpu.sdk.interpolationClock, &gpu.sdk.realClock, &gpu.sdk.generatedClock})
            timer->init(gpu.d, UINT(mode.length));
    }
    if (mode.layers && mode.settings.fg) {
        gpu.auditPrefix = prefix;
        gpu.auditFrame = uint64_t(mode.length / 2);
    }
    auto& overlay = game.overlay;
    overlay.width = int(gpu.ow);
    overlay.height = int(gpu.oh);
    overlay.antiLag = gpu.sdk.lagReady && gpu.sdk.lagOn;
    overlay.provider = gpu.sdk.scaler.name;
    overlay.interpolate = gpu.sdk.fg != nullptr;
    overlay.frameGen = gpu.sdk.generator.name;
    overlay.rayTracing = mode.settings.rt;
    if (!mode.test) {
        if (!mode.noSound) {
            try {
                overlay.mute = !game.sound.init();
            } catch (const std::exception& e) {
                overlay.mute = true;
                log << "Audio: " << e.what() << "\n";
            }
        } else
            overlay.mute = true;
        RAWINPUTDEVICE mouse{1, 2, 0, hwnd};
        if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse)))
            throw std::runtime_error("Raw mouse input unavailable");
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
        if (mode.practice)
            game.startDrill();
    }
    auto before = Clock::now();
    auto visibleStart = before;
    double carry = 0, avg = 8.33;
    int n = 0;
    while (!game.done && (!mode.test || n < mode.length)) {
        if ((mode.presentTest || mode.fullDisplay) && n == 6) {
            ShowWindow(hwnd, mode.fullDisplay ? SW_SHOW : SW_SHOWNOACTIVATE);
            visibleStart = Clock::now();
        }
        if (mode.seconds && n > 6 && Clock::now() - visibleStart >= std::chrono::seconds(mode.seconds))
            break;
        gpu.begin(!mode.test || ((mode.presentTest || mode.fullDisplay) && n >= 6));
        overlay.asyncSkin = gpu.config.asyncSkin;
        auto now = Clock::now();
        double ms = std::chrono::duration<double, std::milli>(now - before).count();
        before = now;
        // Step to each queued input edge before delivering it. DWORD subtraction
        // also works when the Windows millisecond timestamp wraps. Only whole
        // milliseconds are consumed, fractional time rolls into the next poll.
        const DWORD pollTime = GetTickCount();
        double elapsed = std::clamp(ms, 0., 125.);
        if (!mode.test && game.active)
            carry += elapsed;
        int due = int(carry);
        carry -= due;
        auto advance = [&](int remaining) {
            while (due > remaining) {
                game.simulate();
                --due;
            }
        };
        MSG msg{};
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT)
                game.done = true;
            if (mode.test && msg.hwnd == hwnd &&
                (msg.message == WM_INPUT || (msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST) ||
                 (msg.message >= WM_MOUSEFIRST && msg.message <= WM_MOUSELAST))) {
                if (mode.fullDisplay && msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE)
                    game.done = true;
                if (msg.message == WM_SYSKEYDOWN || msg.message == WM_SYSKEYUP)
                    DispatchMessage(&msg);
                continue;
            }
            if (!mode.test && msg.hwnd == hwnd &&
                (msg.message == WM_INPUT || (msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST) ||
                 (msg.message >= WM_MOUSEFIRST && msg.message <= WM_MOUSELAST))) {
                auto age = static_cast<int32_t>(pollTime - msg.time);
                advance(std::clamp(int(age), 0, due));
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (game.done)
            break;
        if (!mode.test && (!game.active || IsIconic(hwnd))) {
            MsgWaitForMultipleObjectsEx(0, nullptr, 120, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            before = Clock::now();
            game.reset = true;
            continue;
        }
        avg = avg * .93 + ms * .07;
        overlay.fps = float(1000 / std::max(.01, avg));
        if (!gpu.results.empty())
            overlay.gpuMs = static_cast<float>(gpu.results.back().gpu);
        if (mode.film) {
            game.showcase(n * 2, mode.length * 2, mode.name);
            game.showcase(n * 2 + 1, mode.length * 2, mode.name);
        } else if (mode.test)
            game.showcase(n, mode.length, mode.name);
        else {
            game.view.time += float(elapsed * .001);
            advance(0);
        }
        scene.update(game.arena, game.view);
        ui.build(game.arena, game.view, overlay);
        bool save = game.capture || (mode.grab && n + 1 == mode.length);
        string file = save ? (mode.test ? prefix : prefix + "-" + std::to_string(GetTickCount64())) : "";
        float delta = mode.test ? 1000.f / (mode.film ? 60 : 120) : float(std::clamp(ms, 1., 125.));
        if (mode.film)
            file = "pipe:rgba";
        gpu.render(scene, game.arena, game.view, ui, delta, ms, game.reset, file, mode.layers);
        game.reset = game.capture = false;
        ++n;
    }
    if (!mode.test)
        ClipCursor(nullptr);
    if (mode.fullDisplay || mode.presentTest) {
        log << "Visible benchmark time "
            << std::chrono::duration<double>(Clock::now() - visibleStart).count() << " seconds"
            << (game.done ? " (interrupted)" : "") << "\n";
    }
    gpu.finish();
    if (mode.fullDisplay || mode.presentTest)
        ShowWindow(hwnd, SW_HIDE);
    report(gpu, mode, prefix, log);
    bool missingCallbacks = false;
    if (mode.test && mode.settings.fg) {
        auto interp = gpu.sdk.interpolationClock.read(gpu.gpuFreq, gpu.asyncFreq);
        auto real = gpu.sdk.realClock.read(gpu.gpuFreq, gpu.asyncFreq);
        auto gen = gpu.sdk.generatedClock.read(gpu.gpuFreq, gpu.asyncFreq);
        std::ofstream out(prefix + "-callbacks.csv");
        out << "frame,interpolation_ms,composite_real_ms,composite_generated_ms\n"
            << std::fixed << std::setprecision(6);
        int measured = 0;
        for (int i = 0; i < n; ++i) {
            out << i;
            for (double value : {interp[i], real[i], gen[i]}) {
                out << ',';
                if (value >= 0)
                    out << value;
                else
                    out << "NA";
            }
            out << '\n';
            if (interp[i] >= 0 && real[i] >= 0 && gen[i] >= 0)
                ++measured;
        }
        out.close();
        if (!out)
            throw std::runtime_error("Cannot export interpolation timestamps");
        log << "Complete callback timestamp sets: " << measured << " / " << n << "\n";
        missingCallbacks = measured != n || gpu.sdk.callbacks != uint64_t(n) ||
                           gpu.realCompositions != uint64_t(n) || gpu.generatedCompositions != uint64_t(n);
    }
    if (mode.tape) {
        tape.close();
        if (!tape)
            throw std::runtime_error("Incomplete scripted replay");
    }
    if (mode.film) {
        if (n != mode.length || game.arena.phase != Phase::Won)
            throw std::runtime_error("Duel recording did not end in victory");
        Sound::exportDuel("../build/" + mode.tag + ".wav", game.effectsLog, n);
        log << "Recorded " << n << " first-person frames at 60 fps, " << game.effectsLog.size()
            << " synthetic sound effects.\n";
    }
    log << "Rendered " << n << " base frames. D3D12 validation " << (gpu.adapter.info ? "on" : "off")
        << ".\n";
    if (missingCallbacks)
        throw std::runtime_error("Incomplete measured FG callbacks. See -callbacks.csv for missing IDs");
    if (gpu.debugErrors || gpu.sdk.errors ||
        (mode.settings.fg && n > 3 &&
         (!gpu.sdk.callbacks || !gpu.realCompositions || !gpu.generatedCompositions)))
        throw std::runtime_error("Validation or interpolation failed. Check the log.");
    if (mode.test && game.done)
        throw std::runtime_error("Test stopped early by the operator");
    DestroyWindow(hwnd);
}
} // namespace
} // namespace ks

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    using namespace ks;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t exe[32768]{};
    GetModuleFileNameW(nullptr, exe, UINT(std::size(exe)));
    std::filesystem::current_path(std::filesystem::path(exe).parent_path());
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool silent = wcsstr(GetCommandLineW(), L"--test") != nullptr;
    std::ofstream log;
    int code = 0;
    try {
        Mode mode;
        std::filesystem::create_directories("../evidence");
        string prefix = "../evidence/" + mode.tag;
        log.open(prefix + ".log");
        if (!log)
            throw std::runtime_error("Cannot create session log");
        log << std::unitbuf;
        run(mode, log, prefix);
    } catch (const std::exception& e) {
        if (!silent)
            ClipCursor(nullptr);
        log << "FAILED: " << e.what() << "\n";
        if (!silent)
            MessageBoxA(nullptr, e.what(), "KINETIC SHARD", MB_ICONERROR | MB_OK);
        code = 1;
    }
    CoUninitialize();
    return code;
}
