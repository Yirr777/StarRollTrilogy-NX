// The Switch layer's start-up and glue with libnx, run before main (userAppInit) and after it (userAppExit):
//
// - The log: stdout and stderr go over TCP to the PC named in nxlink_host.txt in the program's folder
//   (sdmc:/switch/<NX_APP_ID>)
//   (port 28772, switch/tools' listener), and are kept in log.txt beside it when no PC answers.
// - NVK (Mesa's Vulkan driver, which RT64 draws with) only offers a GPU it knows as conformant without
//   NVK_I_WANT_A_BROKEN_VULKAN_DRIVER; the Tegra X1 is not one.
// - Threads: libnx starts every thread pinned to the process's default core, with newlib's small default stack. Each
//   thread made with pthread_create (std::thread: the game's threads, the process scheduler's, RT64's queues and shader
//   compilers) gets at least ThreadStack and may run on any of the three application cores, its ideal core the next
//   in turn. libnx can't detach a thread: a detached one is joined once it finishes, by a reaper thread.
// - abort: libnx's exits silently; a fault makes Atmosphere write a crash report with the PC.
// - Title mode only: started from the album the process gets a few hundred MiB, too little for the game, so an error
//   screen says how to start it and the program exits.
// - Video capture (hold Capture), when the title's control.nacp allows it (the forwarder's does).
// - The screen does not dim or sleep by itself while the game runs: Mario Party's computer players take long turns
//   without a button pressed.
// - Saves: each file in saves/ that changed since the last start is copied to saves/backups/<name>.1, the older copies
//   moved up to .5 (the SD card's rename fails onto an existing file, so the oldest goes first).
// - Logs: with no PC listening the log goes to log.txt, and the last nine runs' logs are kept in logs/.
// - The screen at its native size: the default window (RT64's swapchain) is made 1920x1080 when the program starts
//   docked and 1280x720 in handheld mode, and nx_input.cpp sizes it again when the mode changes.
// - Clocks (below), given back to the system as they were when the program exits.
// - env.txt beside the .nro: KEY=VALUE lines (# for a comment) set as environment variables before anything reads
//   them, for trying a driver or RT64 setting without a new build (Mesa's disk shader cache, for one:
//   MESA_SHADER_CACHE_DIR=sdmc:/switch/<NX_APP_ID>/cache, untried on Horizon).

#include <switch.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

// The program's folder and name, from switch/switch_post.cmake (NX_APP_ID, NX_APP_NAME): this layer serves every
// Mario Party recomp built for the Switch (MP1, and MP2, MP3 and Trinity, which builds on MP3's project).
#ifndef NX_APP_ID
#define NX_APP_ID "starroll"
#endif
#ifndef NX_APP_NAME
#define NX_APP_NAME "Star Roll"
#endif
#define MP_DIR "sdmc:/switch/" NX_APP_ID

extern "C" int __real_pthread_join(pthread_t thread, void **value);

namespace {
    constexpr uint16_t LogPort = 28772;
    constexpr size_t ThreadStack = 2u * 1024u * 1024u;

    bool connect_log() {
        FILE *host = fopen(MP_DIR "/nxlink_host.txt", "r");
        if (host == nullptr) {
            return false;
        }
        char address[64] = {};
        bool ok = fgets(address, sizeof address, host) != nullptr;
        fclose(host);
        address[strcspn(address, " \r\n")] = '\0';
        sockaddr_in sa = {};
        sa.sin_family = AF_INET;
        sa.sin_port = htons(LogPort);
        if (!ok || !inet_aton(address, &sa.sin_addr)) {
            return false;
        }
        int s = socket(AF_INET, SOCK_STREAM, 0);
        if (s < 0) {
            return false;
        }
        if (connect(s, reinterpret_cast<sockaddr *>(&sa), sizeof sa) != 0) {
            close(s);
            return false;
        }
        dup2(s, STDOUT_FILENO);
        dup2(s, STDERR_FILENO);
        return true;
    }

    // A thread made through __wrap_pthread_create: its start, and whether it has finished and been detached, for the
    // reaper (below).
    struct ThreadRecord {
        void *(*start)(void *);
        void *arg;
        int ideal;
        pthread_t id{};
        bool done = false;
        bool detached = false;
    };

    std::atomic<uint32_t> thread_count{0};
    std::mutex records_mutex;
    std::map<pthread_t, ThreadRecord *> records;
    bool reaper_started = false;

    // Detached threads that have finished, joined so that libnx frees their stacks.
    void reap(std::vector<ThreadRecord *> &finished) {
        for (ThreadRecord *rec : finished) {
            __real_pthread_join(rec->id, nullptr);
            delete rec;
        }
        finished.clear();
    }

    void *reaper_loop(void *) {
        std::vector<ThreadRecord *> finished;
        for (;;) {
            {
                std::lock_guard lock{ records_mutex };
                for (auto it = records.begin(); it != records.end();) {
                    if (it->second->done && it->second->detached) {
                        finished.push_back(it->second);
                        it = records.erase(it);
                    }
                    else {
                        ++it;
                    }
                }
            }
            reap(finished);
            svcSleepThread(50'000'000);
        }
        return nullptr;
    }

    void *thread_trampoline(void *p) {
        ThreadRecord *rec = static_cast<ThreadRecord *>(p);
        svcSetThreadCoreMask(CUR_THREAD_HANDLE, rec->ideal, 0x7);
        void *result = rec->start(rec->arg);
        std::lock_guard lock{ records_mutex };
        rec->done = true;
        return result;
    }
}


// Clocks, by power profile, as sys-clk keeps them: on the battery in handheld the GPU goes no higher than 460.8 MHz
// (the console's own top handheld profile, the cap sys-clk keeps for the battery's sake); on a charger that gives the
// console enough power (PsmChargerType_EnoughPower: the official one and USB-PD chargers), 768 MHz, the docked clock,
// which RT64 needs for 720p at 60 fps. The charger is checked by the same keeper, and nx_input.cpp reads it
// (nx_charging) to switch the Framerate's Auto between 30 and 60.
//
// The boost mode (ApmCpuBoostMode_FastLoad) gives the CPU 1785 MHz but drops the GPU to 76.8 MHz, which held
// RT64 at 15 fps at Original 2x. So the CPU alone is set to 1785 MHz through clkrst, and in handheld the GPU to
// 460.8 MHz on the battery or 768 MHz on a charger (docked it keeps the system's 768 MHz), checked every 2 s by a thread of its own, since the system sets
// its own clocks again on a dock, an undock or a wake.
static ClkrstSession s_cpu_clock, s_gpu_clock;
static bool s_clocks_open = false;
static u32 s_cpu_hz_before = 0, s_gpu_hz_before = 0;
static Thread s_clock_thread;
static volatile bool s_clock_run = false;
// The Graphics tab's Faster GPU in Handheld (nx_options.cpp); whether the keeper raised the GPU, to give it back.
static volatile bool s_faster_gpu = true;
static bool s_gpu_raised = false;
static volatile bool s_charging = false;
static bool s_psm_open = false;

extern "C" bool nx_charging() { return s_charging; }

static void check_charger() {
    if (!s_psm_open)
        return;
    PsmChargerType type = PsmChargerType_Unconnected;
    if (R_FAILED(psmGetChargerType(&type)))
        return;
    const bool charging = type == PsmChargerType_EnoughPower;
    static int reported_type = -1;
    if (int(type) != reported_type) {
        reported_type = int(type);
        printf("[nx] charger %d (%s)\n", int(type), charging ? "charging: GPU may run at 768 MHz" : "battery profile");
    }
    s_charging = charging;
}

// The GPU at exactly hz, up or down (set_clock only raises).
static void set_gpu_exact(u32 want) {
    u32 hz = 0;
    if (R_FAILED(clkrstGetClockRate(&s_gpu_clock, &hz)) || hz == want)
        return;
    Result rc = clkrstSetClockRate(&s_gpu_clock, want);
    printf("[nx] GPU clock %u -> %u MHz%s\n", hz / 1000000u, want / 1000000u, R_SUCCEEDED(rc) ? "" : " (failed)");
}

extern "C" void nx_set_faster_gpu(bool on) {
    if (s_faster_gpu != on)
        printf("[nx] Faster GPU in Handheld %s\n", on ? "on" : "off");
    s_faster_gpu = on;
}

static void set_clock(ClkrstSession *session, u32 want, const char *name) {
    u32 hz = 0;
    Result get_rc = clkrstGetClockRate(session, &hz);
    static int reported = 0;
    if (reported < 2) {
        reported++;
        printf("[nx] %s clock now %u MHz (rc 0x%x)\n", name, hz / 1000000u, (unsigned)get_rc);
    }
    if (R_FAILED(get_rc) || hz >= want)
        return;
    Result rc = clkrstSetClockRate(session, want);
    printf("[nx] %s clock %u -> %u MHz%s\n", name, hz / 1000000u, want / 1000000u, R_SUCCEEDED(rc) ? "" : " (failed)");
}

static void clock_keeper(void *) {
    while (s_clock_run) {
        set_clock(&s_cpu_clock, 1785000000u, "CPU");
        check_charger();
        if (appletGetOperationMode() == AppletOperationMode_Handheld) {
            if (s_faster_gpu) {
                set_gpu_exact(s_charging ? 768000000u : 460800000u);
                s_gpu_raised = true;
            } else if (s_gpu_raised) {
                s_gpu_raised = false;
                if (s_gpu_hz_before != 0 && s_gpu_hz_before < 460800000u) {
                    clkrstSetClockRate(&s_gpu_clock, s_gpu_hz_before);
                    printf("[nx] GPU clock back to %u MHz\n", s_gpu_hz_before / 1000000u);
                }
            }
        } else {
            // Docked: 768 MHz, the system's own docked clock, in case the profile it gave the program is lower.
            s_gpu_raised = false;
            u32 hz = 0;
            static u32 reported_docked_hz = 0;
            if (R_SUCCEEDED(clkrstGetClockRate(&s_gpu_clock, &hz)) && hz != reported_docked_hz) {
                reported_docked_hz = hz;
                printf("[nx] docked: GPU clock %u MHz\n", hz / 1000000u);
            }
            if (hz != 0 && hz < 768000000u)
                set_gpu_exact(768000000u);
        }
        for (int i = 0; i < 20 && s_clock_run; i++)
            svcSleepThread(100000000ull);
    }
}

static void start_clock_keeper() {
    Result rc = hosversionAtLeast(8, 0, 0) ? clkrstInitialize() : MAKERESULT(Module_Libnx, LibnxError_IncompatSysVer);
    if (R_FAILED(rc)) {
        printf("[nx] clkrst unavailable (0x%x): clocks left to the system\n", (unsigned)rc);
        return;
    }
    Result cpu_rc = clkrstOpenSession(&s_cpu_clock, PcvModuleId_CpuBus, 3);
    Result gpu_rc = R_SUCCEEDED(cpu_rc) ? clkrstOpenSession(&s_gpu_clock, PcvModuleId_GPU, 3) : cpu_rc;
    if (R_FAILED(cpu_rc) || R_FAILED(gpu_rc)) {
        printf("[nx] clkrst sessions failed (CPU 0x%x, GPU 0x%x)\n", (unsigned)cpu_rc, (unsigned)gpu_rc);
        if (R_SUCCEEDED(cpu_rc)) clkrstCloseSession(&s_cpu_clock);
        clkrstExit();
        return;
    }
    s_clocks_open = true;
    s_psm_open = R_SUCCEEDED(psmInitialize());
    if (!s_psm_open)
        printf("[nx] psm unavailable: the battery profile always\n");
    clkrstGetClockRate(&s_cpu_clock, &s_cpu_hz_before);
    clkrstGetClockRate(&s_gpu_clock, &s_gpu_hz_before);
    s_clock_run = true;
    if (R_SUCCEEDED(threadCreate(&s_clock_thread, clock_keeper, nullptr, nullptr, 0x4000, 0x20, -2)))
        threadStart(&s_clock_thread);
    else
        s_clock_run = false;
}

static void stop_clock_keeper() {
    if (!s_clocks_open)
        return;
    if (s_clock_run) {
        s_clock_run = false;
        threadWaitForExit(&s_clock_thread);
        threadClose(&s_clock_thread);
    }
    if (s_cpu_hz_before != 0)
        clkrstSetClockRate(&s_cpu_clock, s_cpu_hz_before);
    if (s_gpu_hz_before != 0 && appletGetOperationMode() == AppletOperationMode_Handheld)
        clkrstSetClockRate(&s_gpu_clock, s_gpu_hz_before);
    clkrstCloseSession(&s_gpu_clock);
    clkrstCloseSession(&s_cpu_clock);
    clkrstExit();
    if (s_psm_open) {
        psmExit();
        s_psm_open = false;
    }
    s_clocks_open = false;
}


// The whole of a file, or nullptr.
static std::vector<unsigned char> *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == nullptr)
        return nullptr;
    auto *data = new std::vector<unsigned char>();
    unsigned char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        data->insert(data->end(), buf, buf + n);
    fclose(f);
    return data;
}

static constexpr int SaveBackups = 5;

static void back_up_save(const char *name) {
    char path[512], from[600], to[600];
    snprintf(path, sizeof path, "saves/%s", name);
    std::vector<unsigned char> *save = read_file(path);
    if (save == nullptr)
        return;
    snprintf(to, sizeof to, "saves/backups/%s.1", name);
    std::vector<unsigned char> *newest = read_file(to);
    bool same = newest != nullptr && *newest == *save;
    delete newest;
    if (!same) {
        snprintf(to, sizeof to, "saves/backups/%s.%d", name, SaveBackups);
        remove(to);
        for (int i = SaveBackups - 1; i >= 1; i--) {
            snprintf(from, sizeof from, "saves/backups/%s.%d", name, i);
            snprintf(to, sizeof to, "saves/backups/%s.%d", name, i + 1);
            rename(from, to);
        }
        snprintf(to, sizeof to, "saves/backups/%s.1", name);
        FILE *copy = fopen(to, "wb");
        bool ok = copy != nullptr && fwrite(save->data(), 1, save->size(), copy) == save->size();
        if (copy != nullptr && fclose(copy) != 0)
            ok = false;
        printf("[nx] save backup %s: %s\n", to, ok ? "written" : "failed");
    }
    delete save;
}

// NVK's shader cache (Mesa's disk cache, which mesa-switch keeps on the SD card): each shader the driver compiles is kept,
// so a scene stutters while its shaders compile only the first time it is seen, not at every start. In the game's
// folder, cache/ (MESA_SHADER_CACHE_DIR; env.txt can move it, or turn it off with MESA_SHADER_CACHE_DISABLE=true).
// The zip can carry one made on a console (cache/ beside the .nro), as Party Board NX (MP4) carries its own.
static void count_files(const std::string& dir, unsigned& files, unsigned long long& bytes) {
    DIR* d = opendir(dir.c_str());
    if (d == nullptr)
        return;
    while (dirent* e = readdir(d)) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        const std::string path = dir + "/" + e->d_name;
        struct stat st;
        if (stat(path.c_str(), &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            count_files(path, files, bytes);
        } else {
            files++;
            bytes += (unsigned long long)st.st_size;
        }
    }
    closedir(d);
}

static void set_up_shader_cache() {
    setenv("MESA_SHADER_CACHE_DIR", MP_DIR "/cache", 0);
    const char* dir = getenv("MESA_SHADER_CACHE_DIR");
    mkdir(dir, 0777);
    unsigned files = 0;
    unsigned long long bytes = 0;
    count_files(dir, files, bytes);
    const char* disabled = getenv("MESA_SHADER_CACHE_DISABLE");
    printf("[nx] shader cache %s: %u files, %llu KB%s\n", dir, files, bytes / 1024,
        disabled != nullptr && strcmp(disabled, "true") == 0 ? " (off in env.txt)" : "");
}

static void back_up_saves() {
    DIR *dir = opendir("saves");
    if (dir == nullptr)
        return;
    mkdir("saves/backups", 0777);
    std::vector<std::string> names;
    while (dirent *entry = readdir(dir)) {
        if (entry->d_type == DT_REG)
            names.emplace_back(entry->d_name);
    }
    closedir(dir);
    for (const std::string &name : names)
        back_up_save(name.c_str());
}

// log.txt of the last nine runs, in logs/log-1.txt (the newest) to logs/log-9.txt.
static void rotate_logs() {
    char from[256], to[256];
    mkdir(MP_DIR "/logs", 0777);
    remove(MP_DIR "/logs/log-9.txt");
    for (int i = 8; i >= 1; i--) {
        snprintf(from, sizeof from, MP_DIR "/logs/log-%d.txt", i);
        snprintf(to, sizeof to, MP_DIR "/logs/log-%d.txt", i + 1);
        rename(from, to);
    }
    rename(MP_DIR "/log.txt", MP_DIR "/logs/log-1.txt");
}

// The default window at the screen's native size: 1920x1080 docked, 1280x720 in handheld mode. RT64's Auto resolution
// follows it, and its swapchain is made again when it changes (plume's getWindowSize reads nwindowGetDimensions).
extern "C" void nx_get_window_size(int *width, int *height) {
    u32 w = 0, h = 0;
    nwindowGetDimensions(nwindowGetDefault(), &w, &h);
    *width = w ? (int)w : 1280;
    *height = h ? (int)h : 720;
}

extern "C" Result nx_size_window_for_mode(bool docked) {
    NWindow *win = nwindowGetDefault();
    const u32 width = docked ? 1920 : 1280, height = docked ? 1080 : 720;
    u32 w = 0, h = 0;
    nwindowGetDimensions(win, &w, &h);
    if (w == width && h == height)
        return 0;
    Result rc = nwindowSetDimensions(win, width, height);
    printf("[nx] window %ux%u -> %ux%u%s (0x%x)\n", w, h, width, height, R_SUCCEEDED(rc) ? "" : " failed", (unsigned)rc);
    return rc;
}

static void load_env_file() {
    FILE *f = fopen(MP_DIR "/env.txt", "r");
    if (f == nullptr)
        return;
    char line[512];
    while (fgets(line, sizeof line, f) != nullptr) {
        line[strcspn(line, "\r\n")] = '\0';
        char *eq = strchr(line, '=');
        if (line[0] == '#' || eq == nullptr || eq == line)
            continue;
        *eq = '\0';
        setenv(line, eq + 1, 1);
        printf("[nx] env.txt: %s=%s\n", line, eq + 1);
    }
    fclose(f);
}

// Started from the album (applet mode) the process gets a few hundred MiB: say how to start it, and exit.
static void require_title_mode() {
    AppletType type = appletGetAppletType();
    if (type == AppletType_Application || type == AppletType_SystemApplication)
        return;
    printf("[nx] applet mode (type %d) has too little memory; exiting\n", (int)type);
    ErrorApplicationConfig error;
    if (R_SUCCEEDED(errorApplicationCreate(&error, NX_APP_NAME " needs the full memory of title mode.",
            "It cannot run from the album, which limits homebrew to a few hundred MiB.\n\n"
            "Start it from the HOME menu instead: hold R while launching any installed game, then pick it in the "
            "homebrew menu, or install its forwarder.")))
        errorApplicationShow(&error);
    exit(1);
}

extern "C" void userAppInit(void) {
    socketInitializeDefault();
    mkdir(MP_DIR, 0777);
    if (!connect_log()) {
        rotate_logs();
        freopen(MP_DIR "/log.txt", "w", stdout);
        freopen(MP_DIR "/log.txt", "a", stderr);
    }
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    printf("[nx] %s, applet type %d\n", NX_APP_NAME, (int)appletGetAppletType());

    require_title_mode();
    load_env_file();
    nx_size_window_for_mode(appletGetOperationMode() == AppletOperationMode_Console);

    setenv("NVK_I_WANT_A_BROKEN_VULKAN_DRIVER", "1", 0);
    set_up_shader_cache();
    start_clock_keeper();
    // Video capture is set up once the settings are read (nx_options.cpp), so that turned off it keeps its memory free.
    // No dimming or sleep while playing. Not appletSetMediaPlaybackState: as a video player the system hides its
    // notices, such as "screenshot saved" and the recording's.
    appletSetIdleTimeDetectionExtension(AppletIdleTimeDetectionExtension_ExtendedUnsafe);
    appletSetAutoSleepDisabled(true);
    // The game keeps its saves, settings and ROM where the program runs from.
    chdir(MP_DIR);
    back_up_saves();
}

extern "C" void userAppExit(void) {
    appletSetAutoSleepDisabled(false);
    appletSetIdleTimeDetectionExtension(AppletIdleTimeDetectionExtension_None);
    stop_clock_keeper();
    fflush(stdout);
    fflush(stderr);
    socketExit();
}

extern "C" int __real_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg);
extern "C" int __wrap_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg) {
    pthread_attr_t sized;
    size_t size = 0;
    if (attr != nullptr) {
        sized = *attr;
        pthread_attr_getstacksize(&sized, &size);
    }
    else {
        pthread_attr_init(&sized);
    }
    if (size < ThreadStack) {
        pthread_attr_setstacksize(&sized, ThreadStack);
    }
    ThreadRecord *rec = new ThreadRecord{ start, arg, int(++thread_count % 3) };
    std::lock_guard lock{ records_mutex };
    int r = __real_pthread_create(thread, &sized, thread_trampoline, rec);
    if (r != 0) {
        delete rec;
        return r;
    }
    rec->id = *thread;
    records[*thread] = rec;
    return 0;
}

// libnx has no pthread_detach (ENOSYS, and std::thread::detach throws: ultramodern's timer thread, the engine's
// process threads). A detached thread is joined by the reaper once it finishes, which frees its stack; the engine
// makes a thread for every game process, so leaving them unjoined would run the console out of memory.
extern "C" int __wrap_pthread_detach(pthread_t thread) {
    std::lock_guard lock{ records_mutex };
    if (!reaper_started) {
        pthread_t reaper;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 64 * 1024);
        reaper_started = __real_pthread_create(&reaper, &attr, reaper_loop, nullptr) == 0;
    }
    auto it = records.find(thread);
    if (it != records.end()) {
        it->second->detached = true;
    }
    return 0;
}

extern "C" int __wrap_pthread_join(pthread_t thread, void **value) {
    int r = __real_pthread_join(thread, value);
    std::lock_guard lock{ records_mutex };
    auto it = records.find(thread);
    if (it != records.end()) {
        delete it->second;
        records.erase(it);
    }
    return r;
}

extern "C" __attribute__((noreturn)) void abort(void) {
    fflush(nullptr);
    volatile int *fault = nullptr;
    *fault = 0;
    for (;;) {
    }
}

// The engine's room-code mailbox loads libcurl with dlopen at run time. Switch homebrew has no dynamic loader, so
// these report "not found" and the mailbox stays off, as on a desktop without libcurl.
extern "C" void* dlopen(const char*, int) { return nullptr; }
extern "C" void* dlsym(void*, const char*) { return nullptr; }
extern "C" int dlclose(void*) { return 0; }
extern "C" char* dlerror(void) { return nullptr; }
// The engine's netplay hands a match over to a relaunched copy of the program (relaunch.cpp); homebrew cannot start a
// second process, so it fails as a desktop's would when the copy will not start.
extern "C" int posix_spawn(void*, const char*, const void*, const void*, char* const[], char* const[]) { return 38; } // ENOSYS
