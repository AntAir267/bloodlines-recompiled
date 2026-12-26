/* Bloodlines Recompiled - the launcher and first-run setup (the AppImage's program).

   The download holds no part of the game: this launcher, the translator (tools/recomp.py) and the
   installer (tools/install.py) on a Python of their own, innoextract (to unpack the Unofficial Patch
   without running it), a C compiler (Zig), and the runtime built ahead of time (lib/, include/). The
   first time it runs it asks for the player's own game folder and the Unofficial Patch 12.0, makes the
   game folder of the two (game/, install.py: every program file checked), translates the game's DLLs to
   C (build/gen), compiles that and links it with the runtime (bin/vtmb). After that it starts the game at
   once, until a new download (another VERSION) builds it again.

   Bundle: <launcher's folder>/../lib/bloodlines-recompiled (or VTMB_BUNDLE): VERSION, FUNCS_SHA256,
   zig/, python/, tools/, builds/, include/, lib/, innoextract. User folder: the game's own,
   ~/.local/share/vtmb-native (VTMB_USER for another).

   Without a window (--setup-from <game folder> [--patch <installer or folder>] [--edition original|basic|plus] [--no-launch]) it does
   the same in the terminal: for tests and for those who prefer it. --setup shows the setup again.

   From Hard Truck 2: Recompiled's launcher (AntAir267). */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define EXE ""
#define TARGET "x86_64-linux-gnu.2.31"
#define PYTHON "python/bin/python3.14"

static char bundle[1024], user[1024];
static char version[128], release[32];

/* ------------------------------------------------------------------ the shared state */
static SDL_Mutex *lock;
static char status[256], detail[1024];
static double progress = -1;            /* 0..1, or < 0 for none */
static volatile int task_done = 1, task_ok = 1;
static int headless;

static void say(const char *st, const char *de)
{
    SDL_LockMutex(lock);
    if (st)
        SDL_strlcpy(status, st, sizeof status);
    if (de)
        SDL_strlcpy(detail, de, sizeof detail);
    SDL_UnlockMutex(lock);
    if (headless)
        SDL_Log("%s%s%s", st ? st : "", st && de && *de ? ": " : "", de ? de : "");
    if (st) {                           /* (the errors too: a windowed program has no terminal) */
        char log[1024];
        SDL_snprintf(log, sizeof log, "%s/setup.log", user);
        SDL_IOStream *lf = SDL_IOFromFile(log, "ab");
        if (lf) {
            SDL_IOprintf(lf, "%s%s%s\n", st, de && *de ? ": " : "", de ? de : "");
            SDL_CloseIO(lf);
        }
    }
}

static void set_progress(double p)
{
    SDL_LockMutex(lock);
    progress = p;
    SDL_UnlockMutex(lock);
}

/* ------------------------------------------------------------------ files */
static void path(char *out, size_t n, const char *a, const char *b)
{
    SDL_snprintf(out, n, "%s/%s", a, b);
}

static int exists(const char *p)
{
    SDL_PathInfo i;
    return SDL_GetPathInfo(p, &i);
}

static char *read_text(const char *p)
{
    size_t n;
    return SDL_LoadFile(p, &n);
}

static int write_text(const char *p, const char *s)
{
    return SDL_SaveFile(p, s, SDL_strlen(s));
}

static void make_dirs(const char *p)
{
    char t[1024];
    SDL_strlcpy(t, p, sizeof t);
    for (char *c = t + 1; *c; c++)
        if (*c == '/') {
            *c = 0;
            SDL_CreateDirectory(t);
            *c = '/';
        }
    SDL_CreateDirectory(t);
}

static SDL_EnumerationResult remove_entry(void *ud, const char *dir, const char *name);

static int is_link(const char *p)
{
    struct stat s;
    return !lstat(p, &s) && S_ISLNK(s.st_mode);
}

/* a link goes, never what it points to: that may be the player's own copy of the game */
static void remove_tree(const char *p)
{
    if (is_link(p)) {
        SDL_RemovePath(p);
        return;
    }
    SDL_EnumerateDirectory(p, remove_entry, NULL);
    SDL_RemovePath(p);
}

static SDL_EnumerationResult remove_entry(void *ud, const char *dir, const char *name)
{
    (void)ud;
    char p[1024];
    SDL_PathInfo i;
    SDL_snprintf(p, sizeof p, "%s%s", dir, name);   /* (dir ends in a separator) */
    if (!is_link(p) && SDL_GetPathInfo(p, &i) && i.type == SDL_PATHTYPE_DIRECTORY)
        remove_tree(p);
    else
        SDL_RemovePath(p);
    return SDL_ENUM_CONTINUE;
}

/* name in folder, ignoring case, into out */
typedef struct { const char *want; char found[256]; } FindName;

static SDL_EnumerationResult find_cb(void *ud, const char *dir, const char *name)
{
    (void)dir;
    FindName *f = ud;
    if (!SDL_strcasecmp(name, f->want)) {
        SDL_strlcpy(f->found, name, sizeof f->found);
        return SDL_ENUM_SUCCESS;
    }
    return SDL_ENUM_CONTINUE;
}

static int child_ci(const char *dir, const char *name, char *out, size_t n)
{
    FindName f = {name, ""};
    SDL_EnumerateDirectory(dir, find_cb, &f);
    if (!f.found[0])
        return 0;
    SDL_snprintf(out, n, "%s/%s", dir, f.found);
    return 1;
}

/* the game's folder: Bin/engine.dll and Vampire/pack000.vpk */
static int is_game_folder(const char *dir)
{
    char d[1024], e[1024];
    return child_ci(dir, "Bin", d, sizeof d) && child_ci(d, "engine.dll", e, sizeof e) &&
           child_ci(dir, "Vampire", d, sizeof d) && child_ci(d, "pack000.vpk", e, sizeof e);
}

/* the patch is in it (which version, install.py checks) */
static int has_patch(const char *dir)
{
    char d[1024], e[1024];
    return child_ci(dir, "Unofficial_Patch", d, sizeof d) && child_ci(d, "gameinfo.txt", e, sizeof e);
}

/* ------------------------------------------------------------------ running the tools */
/* Runs argv, waits; its output (stdout and stderr) goes to the setup log, and its last lines are
   kept for an error message. Returns its exit code (-1: not started). */
static char last_output[2048];

static void log_run(const char *const *argv, const char *out, int code)
{
    char log[1024];
    path(log, sizeof log, user, "setup.log");
    SDL_IOStream *lf = SDL_IOFromFile(log, "ab");
    if (!lf)
        return;
    SDL_IOprintf(lf, "$");
    for (int i = 0; argv[i]; i++)
        SDL_IOprintf(lf, " %s", argv[i]);
    SDL_IOprintf(lf, "\n%s\n[exit %d]\n", out ? out : "", code);
    SDL_CloseIO(lf);
}


static SDL_Process *spawn(const char *const *argv)
{
    SDL_PropertiesID pr = SDL_CreateProperties();
    SDL_SetPointerProperty(pr, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)argv);
    SDL_SetNumberProperty(pr, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(pr, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(pr);
    SDL_DestroyProperties(pr);
    return p;
}

static void keep_tail(const char *out, size_t n)
{
    last_output[0] = 0;
    if (out) {
        size_t k = n > sizeof last_output - 1 ? n - (sizeof last_output - 1) : 0;
        SDL_strlcpy(last_output, out + k, sizeof last_output);
    }
}

static int run(const char *const *argv)
{
    SDL_Process *p = spawn(argv);
    if (!p) {
        SDL_snprintf(last_output, sizeof last_output, "cannot start %s: %s", argv[0], SDL_GetError());
        return -1;
    }
    size_t n = 0;
    int code = -1;
    char *out = SDL_ReadProcess(p, &n, &code);
    log_run(argv, out, code);
    keep_tail(out, n);
    SDL_free(out);
    SDL_DestroyProcess(p);
    return code;
}

/* the bundle's Python running one of its tools */
static int run_tool(const char *tool, const char *const *args)
{
    char py[1024], t[1024];
    path(py, sizeof py, bundle, PYTHON);
    SDL_snprintf(t, sizeof t, "%s/tools/%s", bundle, tool);
    const char *argv[16] = {py, "-E", "-s", "-B", t};
    int k = 5;
    for (int i = 0; args[i] && k < 15; i++)
        argv[k++] = args[i];
    argv[k] = NULL;
    return run(argv);
}

/* ------------------------------------------------------------------ the steps */
/* the one the game starts with (all that the patch file holds are set up; the game's menu switches): basic is the
   patch installer's default */
static const char *const editions[] = {"basic", "plus", "original"};
static int start_with;
static char patch[1024];                /* the Unofficial Patch: its installer or a folder */

static int game_installed(void)
{
    char g[1024], e[1024];
    path(g, sizeof g, user, "game");
    return is_game_folder(g) && has_patch(g) && child_ci(g, "vtmb-start.exe", e, sizeof e);
}

/* p (its links followed) is folder dir or in it */
static int is_inside(const char *p, const char *dir)
{
    size_t n = SDL_strlen(dir);
    return !SDL_strncmp(p, dir, n) && (!p[n] || p[n] == '/');
}

static int there(const char *p)          /* a link counts, whatever it points to */
{
    struct stat s;
    return !lstat(p, &s);
}

static char kept[1200];                 /* where a folder with the player's own files went ("": none) */

/* p out of the way: a link goes (never what it points to), a folder that is just as setup left it is deleted, and
   any other holds something of the player's (a mod, a changed setting): it is kept, as game.kept-N */
static int put_away(const char *p, const char *g)
{
    const char *args[] = {p, "--touched", NULL};
    if (!there(p))
        return 1;
    if (is_link(p) || run_tool("install.py", args) == 0) {
        remove_tree(p);
        return !there(p);
    }
    for (int i = 1; i < 1000; i++) {
        char k[1200];
        SDL_snprintf(k, sizeof k, "%s.kept-%d", g, i);
        if (there(k))
            continue;
        if (rename(p, k))
            return 0;
        SDL_strlcpy(kept, k, sizeof kept);
        SDL_Log("kept, with files that setup did not put there: %s", k);
        return 1;
    }
    return 0;
}

/* a setup stopped between swap_in's two renames left the older copy as game.old: back it goes */
static void swap_repair(void)
{
    char g[1024], old[1024];
    path(g, sizeof g, user, "game");
    path(old, sizeof old, user, "game.old");
    if (there(old) && !there(g))
        rename(old, g);
}

/* the new copy, whole and checked, in the older one's place; if it can't be, the older one stays */
static int swap_in(const char *next, const char *g, const char *old)
{
    int had = there(g);
    if (had && rename(g, old))
        return 0;
    if (rename(next, g)) {
        if (had)
            rename(old, g);
        return 0;
    }
    put_away(old, g);                   /* (saved games are elsewhere) */
    return 1;
}

/* the game's folder and the patch into game/ (tools/install.py) */
static int install(const char *src)
{
    char g[1024], next[1024], old[1024];
    path(g, sizeof g, user, "game");
    path(next, sizeof next, user, "game.next");
    path(old, sizeof old, user, "game.old");
    swap_repair();
    char *real_src = realpath(src, NULL), *real_patch = patch[0] ? realpath(patch, NULL) : NULL;
    const char *const ours[] = {g, next, old};
    int own = 0;
    for (int i = 0; i < 3; i++) {
        char *real = is_link(ours[i]) ? NULL : realpath(ours[i], NULL);
        own |= real && ((real_src && is_inside(real_src, real)) || (real_patch && is_inside(real_patch, real)));
        free(real);
    }
    static char from[1024];             /* (its links followed: game/ itself may be one, and goes) */
    SDL_strlcpy(from, real_src ? real_src : src, sizeof from);
    if (real_patch)
        SDL_strlcpy(patch, real_patch, sizeof patch);
    free(real_src), free(real_patch);
    if (own) {
        say("Choose another folder", "That one is the port's own copy (or in it), which this setup replaces. Choose the game's own folder.");
        return 0;
    }
    say("Checking your copy of the game", "");
    set_progress(-1);
    const char *check[] = {from, "--check", NULL};      /* (before an older copy goes) */
    int code = run_tool("install.py", check);
    if (code != 0) {
        say(code == 3 ? "This copy of the game can't be used" : "Could not check the game's files", last_output);
        return 0;
    }
    say("Copying the game's files", "from your copy and the Unofficial Patch (nothing in them is run, only read)");
    /* (what a stopped setup left; game/ itself stays until the new copy is whole) */
    if (!put_away(next, g) || !put_away(old, g)) {
        say("There is a folder in the way", "An older game.next or game.old in the user folder could not be moved. Move it somewhere else, then try again.");
        return 0;
    }
    char inno[1024];
    path(inno, sizeof inno, bundle, "innoextract" EXE);
    const char *args[] = {from, "--to", next, "--innoextract", inno, "--edition", editions[start_with], patch[0] ? "--patch" : NULL, patch, NULL};
    code = run_tool("install.py", args);
    if (code != 0) {                    /* (install.py leaves no game.next then) */
        say(code == 2 ? "This isn't the version the port knows" : "Could not copy the game's files", last_output);
        return 0;
    }
    if (!swap_in(next, g, old)) {
        put_away(next, g);
        say("Could not put the new copy in place", "The older one is still there. Close anything that uses the game's folder, then try again.");
        return 0;
    }
    return 1;
}

static char (*names)[32];               /* the generated C files */
static int nnames, cap_names;

static SDL_EnumerationResult name_cb(void *ud, const char *dir, const char *name)
{
    (void)ud, (void)dir;
    size_t n = SDL_strlen(name);
    if (n > 2 && n < sizeof names[0] && !SDL_strcmp(name + n - 2, ".c")) {
        if (nnames == cap_names) {
            void *p = SDL_realloc(names, sizeof names[0] * (cap_names = cap_names ? cap_names * 2 : 512));
            if (!p)
                return SDL_ENUM_FAILURE;
            names = p;
        }
        SDL_strlcpy(names[nnames++], name, sizeof names[0]);
    }
    return SDL_ENUM_CONTINUE;
}

static int by_name(const void *a, const void *b) { return SDL_strcmp(a, b); }

/* the game's DLLs to C, then compiled (several at once) and linked with the runtime */
static int build_game(void)
{
    char zig[1024], gen[1024], obj[1024], bin[1024], cfg[1024], inc[1024], cache[1024];
    path(zig, sizeof zig, bundle, "zig/zig" EXE);
    path(gen, sizeof gen, user, "build/gen");
    path(obj, sizeof obj, user, "build/obj");
    path(bin, sizeof bin, user, "bin");
    path(cfg, sizeof cfg, bundle, "builds/vtmb.py");
    path(inc, sizeof inc, bundle, "include");
    path(cache, sizeof cache, user, "build/zig-cache");
    char g[1024];
    path(g, sizeof g, user, "game");
    if (!game_installed()) {
        say("The game's files are missing", "the user folder's game/ is not complete");
        return 0;
    }
    remove_tree(gen);                   /* (what a stopped run left) */
    make_dirs(gen);
    make_dirs(obj);
    make_dirs(bin);
    make_dirs(cache);                   /* (before the compilers start: they race to make it otherwise) */
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "ZIG_GLOBAL_CACHE_DIR", cache, true);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "ZIG_LOCAL_CACHE_DIR", cache, true);

    say("Translating the game", "its DLLs to C, on this computer (a few minutes)");
    set_progress(-1);
    const char *targs[] = {g, cfg, gen, NULL};
    if (run_tool("recomp.py", targs) != 0) {
        say("Translating failed", last_output);
        return 0;
    }
    /* the runtime was built against this very translation: its declarations must match */
    char want_p[1024], have_p[1024];
    path(want_p, sizeof want_p, bundle, "FUNCS_SHA256");
    path(have_p, sizeof have_p, gen, "funcs.sha256");
    char *want = read_text(want_p);
    {
        /* (sha256 of gen/funcs.h, by the bundle's Python: no other tool needed) */
        char fh[1024], py[1024];
        path(fh, sizeof fh, gen, "funcs.h");
        path(py, sizeof py, bundle, PYTHON);
        char code[1400];
        SDL_snprintf(code, sizeof code,
                     "import hashlib;open(r'%s','w').write(hashlib.sha256(open(r'%s','rb').read()).hexdigest())", have_p, fh);
        const char *argv[] = {py, "-E", "-s", "-c", code, NULL};
        run(argv);
    }
    char *have = read_text(have_p);
    int match = want && have && !SDL_strncmp(want, have, 64);
    SDL_free(want);
    SDL_free(have);
    if (!match) {
        say("The translation doesn't match this download", "please report it (setup.log in the user folder)");
        return 0;
    }

    /* the generated files */
    nnames = 0;
    SDL_EnumerateDirectory(gen, name_cb, NULL);
    if (!nnames) {
        say("Translating failed", "no C files came out");
        return 0;
    }
    SDL_qsort(names, (size_t)nnames, sizeof names[0], by_name);

    int jobs = SDL_GetNumLogicalCPUCores();
    jobs = jobs > 2 ? jobs - 1 : 1;
    if (SDL_getenv("VTMB_JOBS"))         /* (fewer, to keep the computer free for other things) */
        jobs = SDL_atoi(SDL_getenv("VTMB_JOBS"));
    if (jobs < 1)
        jobs = 1;
    int ram_jobs = SDL_GetSystemRAM() / 1024;           /* (about 1 GB each at worst) */
    if (ram_jobs > 0 && jobs > ram_jobs)
        jobs = ram_jobs;
    if (jobs > 16)
        jobs = 16;
    SDL_Process *procs[16] = {0};
    int which[16];
    int next = 0, done = 0, failed = 0;
    char (*objs)[1024] = SDL_calloc((size_t)nnames, sizeof *objs);
    if (!objs) {
        say("Compiling failed", "out of memory");
        return 0;
    }
    say("Building the game", "compiling the translated code (several minutes, once)");
    while (done < nnames && !failed) {
        for (int j = 0; j < jobs && next < nnames; j++) {
            if (procs[j])
                continue;
            char src[1024];
            path(src, sizeof src, gen, names[next]);
            SDL_snprintf(objs[next], sizeof objs[0], "%s/%.*s.o", obj, (int)(SDL_strlen(names[next]) - 2), names[next]);
            const char *argv[] = {zig, "cc", "-target", TARGET, "-std=gnu11", "-O1", "-w", "-DCPU_FAST_MEM",
                                  "-fno-strict-aliasing", "-frounding-math", "-fno-slp-vectorize",
                                  "-fPIE",
                                  "-I", inc, "-I", gen, "-c", src, "-o", objs[next], NULL};
            procs[j] = spawn(argv);
            if (!procs[j]) {
                SDL_snprintf(last_output, sizeof last_output, "cannot start the compiler: %s", SDL_GetError());
                failed = 1;
                break;
            }
            which[j] = next++;
        }
        for (int j = 0; j < jobs; j++) {
            int code;
            if (procs[j] && SDL_WaitProcess(procs[j], false, &code)) {
                size_t n;
                char *out = SDL_ReadProcess(procs[j], &n, NULL);
                if (code != 0) {
                    SDL_snprintf(last_output, sizeof last_output, "%s: %s", names[which[j]], out ? out : "");
                    failed = 1;
                }
                SDL_free(out);
                SDL_DestroyProcess(procs[j]);
                procs[j] = NULL;
                done++;
                set_progress(0.9 * done / nnames);
                char m[256];
                SDL_snprintf(m, sizeof m, "compiled %d of %d parts", done, nnames);
                say(NULL, m);
            }
        }
        SDL_Delay(50);
    }
    for (int j = 0; j < jobs; j++)
        if (procs[j]) {
            SDL_WaitProcess(procs[j], true, NULL);
            SDL_DestroyProcess(procs[j]);
        }
    if (failed) {
        SDL_free(objs);
        say("Compiling failed", last_output);
        return 0;
    }

    say("Building the game", "linking it with the runtime");
    char out[1024], lib[1024], rt[1024], stubs[1024];
    path(out, sizeof out, bin, "vtmb" EXE);
    path(lib, sizeof lib, bundle, "lib");
    path(rt, sizeof rt, bundle, "lib/libruntime.a");
    path(stubs, sizeof stubs, bundle, "lib/stubs");
    const char **largv = SDL_calloc((size_t)nnames + 64, sizeof *largv);
    if (!largv) {
        SDL_free(objs);
        say("Linking failed", "out of memory");
        return 0;
    }
    int k = 0;
    largv[k++] = zig, largv[k++] = "cc", largv[k++] = "-target", largv[k++] = TARGET;
    largv[k++] = "-fPIE", largv[k++] = "-pie", largv[k++] = "-rdynamic";
    largv[k++] = "-Wl,--wrap=msaa_device,--wrap=msaa_reset";
    largv[k++] = "-o", largv[k++] = out;
    for (int i = 0; i < nnames; i++)
        largv[k++] = objs[i];
    largv[k++] = "-Wl,--whole-archive", largv[k++] = rt, largv[k++] = "-Wl,--no-whole-archive";
    largv[k++] = "-L", largv[k++] = lib, largv[k++] = "-L", largv[k++] = stubs;
    largv[k++] = "-lSDL3", largv[k++] = "-lavformat", largv[k++] = "-lavcodec";
    largv[k++] = "-lswresample", largv[k++] = "-lavutil";
    largv[k++] = "-lz", largv[k++] = "-lm", largv[k++] = "-ldl", largv[k++] = "-pthread";
    largv[k++] = "-Wl,--allow-shlib-undefined";
    largv[k] = NULL;
    int linked = run(largv);
    SDL_free(largv);
    SDL_free(objs);
    if (linked != 0) {
        say("Linking failed", last_output);
        return 0;
    }
    char stamp[1024], build[1024];
    path(stamp, sizeof stamp, bin, "VERSION");
    write_text(stamp, version);
    path(build, sizeof build, user, "build");
    remove_tree(build);                 /* (the C and the objects: not needed now) */
    set_progress(1);
    char m[1500];
    SDL_snprintf(m, sizeof m, "Vampire: The Masquerade - Bloodlines is ready.%s%s", kept[0] ? " The older game folder had files that "
                 "setup did not put there (a mod, a changed setting), so it was kept: " : "", kept);
    say("Built", m);
    return 1;
}

/* ------------------------------------------------------------------ tasks */
static char source[1024];               /* the player's game folder */

static int setup_task(void *unused)
{
    (void)unused;
    int ok = 1;
    if (source[0])
        ok = install(source);
    else if (!game_installed()) {
        say("The game's files are missing", "choose the folder where the game is installed");
        ok = 0;
    }
    if (ok)
        ok = build_game();
    task_ok = ok;
    task_done = 1;
    return 0;
}

static void start(SDL_ThreadFunction fn)
{
    task_done = 0;
    task_ok = 1;
    SDL_Thread *t = SDL_CreateThread(fn, "setup", NULL);
    SDL_DetachThread(t);
}

static int built(void)
{
    char stamp[1024], g[1024];
    path(stamp, sizeof stamp, user, "bin/VERSION");
    char *s = read_text(stamp);
    int ok = s && !SDL_strcmp(s, version);
    SDL_free(s);
    path(g, sizeof g, user, "bin/vtmb" EXE);
    return ok && exists(g) && game_installed();
}

static void launch_game(int argc, char **argv)
{
    char g[1024], log[1024], game[1024];
    path(g, sizeof g, user, "bin/vtmb" EXE);
    path(log, sizeof log, user, "last-run.log");
    path(game, sizeof game, user, "game");
    const char *args[64];
    int k = 0;
    args[k++] = g;
    args[k++] = "--user", args[k++] = user, args[k++] = "--game", args[k++] = game;
    args[k++] = "--logfile", args[k++] = log;
    int hidden = 0;                     /* (with arguments and no --window the game runs without one) */
    for (int i = 1; i < argc; i++)
        hidden |= !SDL_strcmp(argv[i], "--test") || !SDL_strcmp(argv[i], "--hidden");
    if (!hidden)
        args[k++] = "--window";
    for (int i = 1; i < argc && k < 62; i++)
        if (SDL_strcmp(argv[i], "--setup") && SDL_strcmp(argv[i], "--no-launch"))
            args[k++] = argv[i];
    args[k] = NULL;
    SDL_PropertiesID pr = SDL_CreateProperties();
    SDL_SetPointerProperty(pr, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetBooleanProperty(pr, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(pr);
    SDL_DestroyProperties(pr);
    if (p)
        SDL_DestroyProcess(p);
}

/* where a copy is often found: Steam's libraries, GOG (Heroic, Wine, Lutris); the patch in Downloads */
typedef struct { char *out; size_t n; int found; } FindCopy;

static SDL_EnumerationResult find_game_cb(void *ud, const char *dir, const char *name)
{
    FindCopy *f = ud;
    char p[1024];
    SDL_snprintf(p, sizeof p, "%s%s", dir, name);
    if ((SDL_strcasestr(name, "bloodlines") || SDL_strcasestr(name, "vampire")) && is_game_folder(p)) {
        SDL_strlcpy(f->out, p, f->n);
        f->found = 1;
        return SDL_ENUM_SUCCESS;
    }
    return SDL_ENUM_CONTINUE;
}

static SDL_EnumerationResult find_patch_cb(void *ud, const char *dir, const char *name)
{
    FindCopy *f = ud;
    size_t n = SDL_strlen(name);
    if (!SDL_strncasecmp(name, "VTMBup120", 9) && n > 4 && !SDL_strcasecmp(name + n - 4, ".exe")) {
        SDL_snprintf(f->out, f->n, "%s%s", dir, name);
        f->found = 1;
        return SDL_ENUM_SUCCESS;
    }
    return SDL_ENUM_CONTINUE;
}

/* the other libraries Steam knows (another drive, a Deck's SD card), from its libraryfolders.vdf */
static int steam_libraries(const char *steam, FindCopy *f)
{
    char p[1024];
    SDL_snprintf(p, sizeof p, "%s/steamapps/libraryfolders.vdf", steam);
    char *t = read_text(p);
    for (char *q = t; q && (q = SDL_strstr(q, "\"path\"")) && !f->found; ) {
        q += 6;
        char *a = SDL_strchr(q, '"'), *b = a ? SDL_strchr(a + 1, '"') : NULL;
        if (!b)
            break;
        SDL_snprintf(p, sizeof p, "%.*s/steamapps/common", (int)(b - a - 1), a + 1);
        if (exists(p))
            SDL_EnumerateDirectory(p, find_game_cb, f);
        q = b + 1;
    }
    SDL_free(t);
    return f->found;
}

static int look(const char *const *places, SDL_EnumerateDirectoryCallback cb, char *out, size_t n)
{
    const char *home = SDL_getenv("HOME");
    FindCopy f = {out, n, 0};
    for (int i = 0; home && places[i] && !f.found; i++) {
        char d[1024];
        SDL_snprintf(d, sizeof d, "%s/%s", home, places[i]);
        if (exists(d))
            SDL_EnumerateDirectory(d, cb, &f);
    }
    return f.found;
}

static void detect(char *game, size_t gn, char *up, size_t un)
{
    static const char *const steam[] = {".local/share/Steam", ".steam/steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam", NULL};
    static const char *const games[] = {"Games", "GOG Games", "Games/Heroic", ".wine/drive_c/GOG Games", NULL};
    static const char *const downloads[] = {"Downloads", "Desktop", NULL};
    const char *home = SDL_getenv("HOME");
    FindCopy f = {game, gn, 0};
    for (int i = 0; home && steam[i] && !f.found; i++) {
        char d[1024];
        SDL_snprintf(d, sizeof d, "%s/%s/steamapps/common", home, steam[i]);
        if (exists(d))
            SDL_EnumerateDirectory(d, find_game_cb, &f);
        SDL_snprintf(d, sizeof d, "%s/%s", home, steam[i]);
        if (!f.found)
            steam_libraries(d, &f);
    }
    if (!f.found)
        look(games, find_game_cb, game, gn);
    look(downloads, find_patch_cb, up, un);
}

/* ------------------------------------------------------------------ drawing (SDL's own 8x8 font) */
static SDL_Window *win;
static SDL_Renderer *ren;
static float unit = 1;                  /* pixels per layout unit (the layout is 1000 x 600) */

static void color(Uint32 rgb, Uint8 a)
{
    SDL_SetRenderDrawColor(ren, (Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb, a);
}

static void rect(float x, float y, float w, float h, Uint32 rgb)
{
    color(rgb, 255);
    SDL_FRect r = {x * unit, y * unit, w * unit, h * unit};
    SDL_RenderFillRect(ren, &r);
}

/* text at layout (x, y), size = the letters' height in layout units; returns its width */
static float text(float x, float y, const char *s, float size, Uint32 rgb)
{
    float k = size * unit / 8.0f;
    if (k < 1)
        k = 1;
    SDL_SetRenderScale(ren, k, k);
    color(rgb, 255);
    SDL_RenderDebugText(ren, x * unit / k, y * unit / k, s);
    SDL_SetRenderScale(ren, 1, 1);
    return (float)SDL_strlen(s) * 8.0f * k / unit;
}

static float text_wrapped(float x, float y, float width, const char *s, float size, Uint32 rgb)
{
    float k = size * unit / 8.0f;
    if (k < 1)
        k = 1;
    int per_line = (int)(width * unit / (8.0f * k));
    if (per_line < 8)
        per_line = 8;
    float yy = y;
    const char *p = s;
    char line[512];
    while (*p) {
        int len = (int)strcspn(p, "\n"), cut = len;
        if (cut > per_line) {
            cut = per_line;
            while (cut > 0 && p[cut] != ' ')
                cut--;
            if (cut == 0)
                cut = per_line;
        }
        if (cut >= (int)sizeof line)
            cut = (int)sizeof line - 1;
        SDL_memcpy(line, p, (size_t)cut);
        line[cut] = 0;
        text(x, yy, line, size, rgb);
        yy += size * 1.5f;
        p += cut;
        while (*p == ' ' || *p == '\n')
            p++;
    }
    return yy - y;
}

/* ------------------------------------------------------------------ the pages */
enum { P_WELCOME, P_WORK, P_DONE, P_ERROR };
enum { B_BUILD, B_PATCH, B_FOLDER, B_EDITION, B_PLAY, B_QUIT, B_BACK };
static int page = P_WELCOME, sel = 0;
static int asking;                      /* what the open dialog chooses: B_FOLDER or B_PATCH */
static int buttons[8], nbuttons;
static SDL_FRect button_rects[8];
static volatile int dialog_done;
static char dialog_result[1024];

static void SDLCALL dialog_cb(void *ud, const char *const *files, int filter)
{
    (void)ud, (void)filter;
    if (files && files[0])
        SDL_strlcpy(dialog_result, files[0], sizeof dialog_result);
    dialog_done = 1;
}

static const char *button_label(int b)
{
    switch (b) {
    case B_BUILD: return "Build the game from these";
    case B_PATCH: return "Choose the Unofficial Patch 12.0 (VTMBup120.15.exe)";
    case B_FOLDER: return "Choose the folder where the game is installed";
    case B_EDITION: return start_with == 1 ? "Start with: Patch Plus, with restored content (change)"
                          : start_with == 2 ? "Start with: the original game (change)"
                                            : "Start with: Patch Basic, mostly fixes (change)";
    case B_PLAY: return "Play";
    case B_QUIT: return "Quit";
    case B_BACK: return "Back";
    }
    return "";
}

static void press(int b)
{
    switch (b) {
    case B_BUILD:
        page = P_WORK;
        start(setup_task);
        break;
    case B_PATCH: {
        static const SDL_DialogFileFilter f[] = {{"The patch's installer", "exe"}};
        asking = b, dialog_done = 0, dialog_result[0] = 0;
        SDL_ShowOpenFileDialog(dialog_cb, NULL, win, f, 1, NULL, false);
        break;
    }
    case B_FOLDER:
        asking = b, dialog_done = 0, dialog_result[0] = 0;
        SDL_ShowOpenFolderDialog(dialog_cb, NULL, win, NULL, false);
        break;
    case B_EDITION:
        start_with = (start_with + 1) % 3;
        break;
    case B_BACK:
        page = P_WELCOME;
        break;
    }
}

static void layout(void)
{
    nbuttons = 0;
    if (page == P_WELCOME) {
        if (source[0] && patch[0] && !has_patch(source))
            buttons[nbuttons++] = B_BUILD;
        buttons[nbuttons++] = B_FOLDER;
        buttons[nbuttons++] = B_PATCH;
        if (patch[0])
            buttons[nbuttons++] = B_EDITION;
        buttons[nbuttons++] = B_QUIT;
    } else if (page == P_DONE) {
        buttons[nbuttons++] = B_PLAY;
        buttons[nbuttons++] = B_QUIT;
    } else if (page == P_ERROR) {
        buttons[nbuttons++] = B_BACK;
        buttons[nbuttons++] = B_QUIT;
    }
    if (sel >= nbuttons)
        sel = nbuttons - 1;
    if (sel < 0)
        sel = 0;
}

/* a long path's end, for one line */
static const char *path_end(const char *p)
{
    static char b[64];
    size_t n = SDL_strlen(p);
    if (n < 54)
        return p;
    size_t from = n - 50;
    while (from > 0 && ((unsigned char)p[from] & 0xc0) == 0x80)
        from--;                         /* (whole UTF-8 letters) */
    SDL_snprintf(b, sizeof b, "...%s", p + from);
    return b;
}

static void draw(void)
{
    int ww, wh;
    SDL_GetWindowSizeInPixels(win, &ww, &wh);
    unit = (float)wh / 600.0f;
    float W = ww / unit;
    color(0x0c1020, 255);
    SDL_RenderClear(ren);
    rect(0, 0, W, 6, 0xd02020);
    float tw = text(48, 36, "Bloodlines Recompiled", 24, 0xe04040);
    text(48 + tw + 16, 46, release, 14, 0x9098b0);
    char st[256], de[1024];
    double pr;
    SDL_LockMutex(lock);
    SDL_strlcpy(st, status, sizeof st);
    SDL_strlcpy(de, detail, sizeof de);
    pr = progress;
    SDL_UnlockMutex(lock);
    float y = 104;
    if (page == P_WELCOME) {
        y += text_wrapped(48, y, W - 96,
                          "An unofficial test version of Vampire: The Masquerade - Bloodlines for Linux. It builds the "
                          "game on this computer, once, from your own unpatched Steam copy and the free Unofficial Patch 12.0. That "
                          "takes a while and about 10 GB of space.", 14, 0xe8e8f0);
        y += 14;
        char m[1200];
        SDL_snprintf(m, sizeof m, "Game: %s%s", source[0] ? path_end(source) : "not chosen yet",
                     source[0] && has_patch(source) ? " (already patched: choose a fresh copy from Steam)" : "");
        y += text_wrapped(48, y, W - 96, m, 14, source[0] && !has_patch(source) ? 0x9ad0ff : 0xffb070) + 6;
        SDL_snprintf(m, sizeof m, "Patch: %s", patch[0] ? path_end(patch) : "not chosen yet");
        text_wrapped(48, y, W - 96, m, 14, patch[0] ? 0x9ad0ff : 0xffb070);
    } else {
        text(48, y, st, 22, page == P_ERROR ? 0xff7060 : 0xffffff);
        y += 40;
        text_wrapped(48, y, W - 96, de, 13, 0xb8b8c8);
        if (page == P_WORK) {
            rect(48, 300, W - 96, 14, 0x303850);
            if (pr >= 0)
                rect(48, 300, (float)((W - 96) * pr), 14, 0xe04040);
            else {
                float t = (float)(SDL_GetTicks() % 1600) / 1600.0f;
                rect(48 + (W - 96 - 120) * t, 300, 120, 14, 0xe04040);
            }
        }
    }
    layout();
    float by = 600 - 60.0f * nbuttons - 20;
    for (int i = 0; i < nbuttons; i++) {
        int on = i == sel;
        rect(48, by, W - 96, 52, on ? 0x38284a : 0x181c34);
        if (on)
            rect(48, by, 6, 52, 0xe04040);
        text(72, by + 18, button_label(buttons[i]), 16, on ? 0xe04040 : 0xe0e0e8);
        button_rects[i] = (SDL_FRect){48, by, W - 96, 52};
        by += 60;
    }
    SDL_RenderPresent(ren);
}

/* ------------------------------------------------------------------ main */
static void find_folders(void)
{
    const char *b = SDL_getenv("VTMB_BUNDLE");
    if (b)
        SDL_strlcpy(bundle, b, sizeof bundle);
    else {
        SDL_snprintf(bundle, sizeof bundle, "%s../lib/bloodlines-recompiled", SDL_GetBasePath());
    }
    const char *u = SDL_getenv("VTMB_USER");
    if (u)
        SDL_strlcpy(user, u, sizeof user);
    else {                              /* (as the game's own) */
        SDL_snprintf(user, sizeof user, "%s/.local/share/vtmb-native", SDL_getenv("HOME"));
    }
    for (char *c = user; *c; c++)
        if (*c == '\\')
            *c = '/';
    for (char *c = bundle; *c; c++)
        if (*c == '\\')
            *c = '/';
    make_dirs(user);
    char vp[1024];
    path(vp, sizeof vp, bundle, "VERSION");
    char *v = read_text(vp);
    SDL_strlcpy(version, v ? v : "unknown", sizeof version);
    SDL_free(v);
    for (char *c = version; *c; c++)
        if (*c == '\n' || *c == '\r')
            *c = 0;
    const char *r = SDL_strrchr(version, '|');
    if (r)
        SDL_strlcpy(release, r + 1, sizeof release);
}

int main(int argc, char **argv)
{
    lock = SDL_CreateMutex();
    find_folders();
    swap_repair();
    int force = 0, no_launch = 0;
    const char *from = NULL;
    for (int i = 1; i < argc; i++) {
        if (!SDL_strcmp(argv[i], "--setup"))
            force = 1;
        else if (!SDL_strcmp(argv[i], "--setup-from") && i + 1 < argc)
            from = argv[++i];
        else if (!SDL_strcmp(argv[i], "--patch") && i + 1 < argc)
            SDL_strlcpy(patch, argv[++i], sizeof patch);
        else if (!SDL_strcmp(argv[i], "--edition") && i + 1 < argc) {
            i++;
            for (int k = 0; k < 3; k++)
                if (!SDL_strcmp(argv[i], editions[k])) start_with = k;
        }
        else if (!SDL_strcmp(argv[i], "--no-launch"))
            no_launch = 1;
    }
    if (from) {                          /* in the terminal */
        headless = 1;
        SDL_strlcpy(source, from, sizeof source);
        setup_task(NULL);
        if (!task_ok) {
            SDL_Log("setup failed: %s: %s", status, detail);
            return 1;
        }
        if (!no_launch)
            launch_game(1, argv);
        return 0;
    }
    if (!force && built()) {
        launch_game(argc, argv);
        return 0;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL: %s", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow("Bloodlines Recompiled", 1000, 600,
                           SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    ren = SDL_CreateRenderer(win, NULL);
    SDL_SetRenderVSync(ren, 1);
    if (game_installed() && !force) {   /* (files there already, a new download: just build) */
        page = P_WORK;
        start(setup_task);
    } else
        detect(source, sizeof source, patch, sizeof patch);
    int quit = 0;
    /* VTMB_LAUNCHER_SHOT=FILE saves each page it shows as FILE-<page>.bmp and quits on the first */
    const char *shot = SDL_getenv("VTMB_LAUNCHER_SHOT");
    int shot_page = -1, page_frames = 0;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            int act = -1;
            switch (e.type) {
            case SDL_EVENT_QUIT: quit = 1; break;
            case SDL_EVENT_GAMEPAD_ADDED: SDL_OpenGamepad(e.gdevice.which); break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.key == SDLK_UP) sel--;
                else if (e.key.key == SDLK_DOWN) sel++;
                else if (e.key.key == SDLK_RETURN || e.key.key == SDLK_SPACE) act = sel;
                else if (e.key.key == SDLK_ESCAPE && page != P_WORK) quit = 1;
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_UP) sel--;
                else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_DOWN) sel++;
                else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || e.gbutton.button == SDL_GAMEPAD_BUTTON_START) act = sel;
                else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST && page == P_ERROR) page = P_WELCOME;
                break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
                    static int held;
                    int d = e.gaxis.value < -20000 ? -1 : e.gaxis.value > 20000 ? 1 : 0;
                    if (d && !held) sel += d;
                    held = d;
                }
                break;
            case SDL_EVENT_MOUSE_MOTION:
                for (int i = 0; i < nbuttons; i++) {
                    SDL_FRect r = button_rects[i];
                    float x = e.motion.x * SDL_GetWindowPixelDensity(win) / unit,
                          y = e.motion.y * SDL_GetWindowPixelDensity(win) / unit;
                    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h)
                        sel = i;
                }
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                float x = e.button.x * SDL_GetWindowPixelDensity(win) / unit,
                      y = e.button.y * SDL_GetWindowPixelDensity(win) / unit;
                for (int i = 0; i < nbuttons; i++) {
                    SDL_FRect r = button_rects[i];
                    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h)
                        act = i;
                }
                break;
            }
            }
            if (act >= 0 && act < nbuttons && page != P_WORK) {
                int b = buttons[act];
                if (b == B_QUIT)
                    quit = 1;
                else if (b == B_PLAY) {
                    launch_game(argc, argv);
                    quit = 1;
                } else
                    press(b);
            }
        }
        if (dialog_done) {                /* a file or folder was chosen */
            dialog_done = 0;
            if (dialog_result[0]) {
                if (asking == B_PATCH)
                    SDL_strlcpy(patch, dialog_result, sizeof patch);
                else if (is_game_folder(dialog_result))
                    SDL_strlcpy(source, dialog_result, sizeof source);
                else {
                    say("That isn't the game's folder", "Choose the one with Bin and Vampire folders in it.");
                    page = P_ERROR;
                }
            }
        }
        if (page == P_WORK && task_done)
            page = task_ok ? P_DONE : P_ERROR, sel = 0;
        draw();
        if (shot) {
            if (page != shot_page)
                shot_page = page, page_frames = 0;
            if (++page_frames == 20) {
                char f[1100];
                SDL_snprintf(f, sizeof f, "%s-%d.bmp", shot, page);
                SDL_Surface *sf = SDL_RenderReadPixels(ren, NULL);
                if (sf) {
                    SDL_SaveBMP(sf, f);
                    SDL_DestroySurface(sf);
                }
                quit = 1;
            }
        }
    }
    SDL_Quit();
    return 0;
}
