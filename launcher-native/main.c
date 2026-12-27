/*
 * NEON VELOCITY — native single-file Windows launcher (.exe)
 *
 * A dependency-free Win32 build of the launcher: neon owner-drawn UI,
 * update checks against updates/latest.json (raw GitHub), streamed
 * downloads with SHA-256 verification, safe staged install with rollback,
 * and one-click PLAY. Build with Scripts/BuildLauncherExe.sh/.bat
 * (Zig cross-compiler) — see launcher-native/BuildLauncherExe.ps1.
 */
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")

#define APP_VERSION "1.0.0"
#define MANIFEST_URL "https://raw.githubusercontent.com/sahajiscoding/coolgameinrust/main/updates/latest.json"
#define GAME_EXE_NAME "NeonVelocity.exe"
#define PLATFORM_KEY "windows-x86_64"

#define IDC_PLAY   1001
#define IDC_UPDATE 1002
#define IDC_CHECK  1003
#define IDC_FOLDER 1004
#define IDC_LOG    1005
#define IDC_BAR    1006
#define IDC_VINST  1007
#define IDC_VLATEST 1008
#define IDC_PATH   1009
#define IDC_STATUS 1010

#define WM_APP_PROGRESS (WM_APP + 1)
#define WM_APP_STATUS   (WM_APP + 2)
#define WM_APP_CHECKDONE (WM_APP + 3)
#define WM_APP_DOWNDONE (WM_APP + 4)

static const wchar_t* WCLASS = L"NeonVelocityLauncherNative";

static HWND g_hwnd = NULL;
static HWND g_hPlay, g_hUpdate, g_hCheck, g_hFolder, g_hLog, g_hBar;
static HWND g_hVInst, g_hVLatest, g_hPath, g_hStatus;
static HFONT g_titleFont = NULL, g_subFont = NULL, g_uiFont = NULL, g_smallFont = NULL;

static char g_exeDir[MAX_PATH * 2];
static char g_installDir[MAX_PATH * 2];
static char g_stageDir[MAX_PATH * 2];
static char g_backupDir[MAX_PATH * 2];
static char g_zipPath[MAX_PATH * 2];
static char g_tmpJson[MAX_PATH * 2];
static char g_gameExe[MAX_PATH * 2];
static char g_installedVer[64];
static char g_latestVer[64];
static char g_dlUrl[2048];
static char g_sha256[128];
static unsigned long long g_dlSize = 0;
static bool g_gameInstalled = false;
static volatile bool g_busy = false;
static char g_logBuf[16384];

/* ------------------------------------------------------------------ utils */
static wchar_t* toWide(const char* s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t* w = (wchar_t*)malloc(sizeof(wchar_t) * (n > 0 ? n : 1));
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    else w[0] = 0;
    return w;
}

static bool fileExists(const char* path) {
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

static bool ciStartsWith(const char* hay, const char* needle) {
    while (*needle) {
        if (tolower((unsigned char)*hay) != tolower((unsigned char)*needle)) return false;
        hay++; needle++;
    }
    return true;
}

static const char* ciFind(const char* hay, const char* needle) {
    size_t nl = strlen(needle);
    if (nl == 0) return hay;
    for (const char* p = hay; *p; p++) {
        if (ciStartsWith(p, needle)) return p;
    }
    return NULL;
}

static int parseVerParts(const char* v, int out[3]) {
    out[0] = out[1] = out[2] = 0;
    if (!v || !*v) return 0;
    int idx = 0;
    const char* p = v;
    while (*p && idx < 3) {
        if (*p >= '0' && *p <= '9') out[idx++] = atoi(p);
        while (*p && *p != '.' ) p++;
        if (*p == '.') p++;
    }
    return idx;
}

/* >0 if a>b, <0 if a<b, 0 if equal (numeric x.y.z compare). */
static int versionCompare(const char* a, const char* b) {
    int pa[3], pb[3];
    parseVerParts(a, pa);
    parseVerParts(b, pb);
    for (int i = 0; i < 3; i++) {
        if (pa[i] != pb[i]) return pa[i] > pb[i] ? 1 : -1;
    }
    return 0;
}

/* Find "key" : "value" in json starting at `from`. Returns false if absent. */
static bool jsonGetString(const char* from, const char* key, char* out, size_t outSize) {
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(from, pat);
    if (!p) return false;
    p = strchr(p + strlen(pat), ':');
    if (!p) return false;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return false;
    p++;
    size_t i = 0;
    while (*p && *p != '"') {
        if (*p == '\\' && *(p + 1)) p++;
        if (i + 1 < outSize) out[i++] = *p;
        p++;
    }
    out[i] = 0;
    return true;
}

static bool jsonGetNumber(const char* from, const char* key, unsigned long long* out) {
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(from, pat);
    if (!p) return false;
    p = strchr(p + strlen(pat), ':');
    if (!p) return false;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (!(*p >= '0' && *p <= '9')) return false;
    *out = strtoull(p, NULL, 10);
    return true;
}

static char* readWholeFile(const char* path, size_t* outLen) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    char* buf = (char*)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = 0;
    if (outLen) *outLen = got;
    return buf;
}

/* ---------------------------------------------------------------- SHA-256 */
typedef struct { uint32_t state[8]; uint64_t bitlen; uint8_t data[64]; uint32_t datalen; } Sha256Ctx;
#define ROTLEFT(a,b) (((a) << (b)) | ((a) >> (32-(b))))
#define ROTRIGHT(a,b) (((a) >> (b)) | ((a) << (32-(b))))
#define CH(x,y,z) (((x) & (y)) ^ (~(x) & (z)))
#define MAJ(x,y,z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define EP0(x) (ROTRIGHT(x,2) ^ ROTRIGHT(x,13) ^ ROTRIGHT(x,22))
#define EP1(x) (ROTRIGHT(x,6) ^ ROTRIGHT(x,11) ^ ROTRIGHT(x,25))
#define SIG0(x) (ROTRIGHT(x,7) ^ ROTRIGHT(x,18) ^ ((x) >> 3))
#define SIG1(x) (ROTRIGHT(x,17) ^ ROTRIGHT(x,19) ^ ((x) >> 10))
static const uint32_t k256[64] = {
   0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
   0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
   0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
   0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
   0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
   0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
   0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
   0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
static void shaTransform(Sha256Ctx* c, const uint8_t data[]) {
    uint32_t m[64]; for (int i = 0, j = 0; i < 16; i++, j += 4) m[i] = (data[j] << 24) | (data[j+1] << 16) | (data[j+2] << 8) | data[j+3];
    for (int i = 16; i < 64; i++) m[i] = SIG1(m[i-2]) + m[i-7] + SIG0(m[i-15]) + m[i-16];
    uint32_t a=c->state[0],b=c->state[1],cc=c->state[2],d=c->state[3],e=c->state[4],f=c->state[5],g=c->state[6],h=c->state[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = h + EP1(e) + CH(e,f,g) + k256[i] + m[i];
        uint32_t t2 = EP0(a) + MAJ(a,b,cc);
        h=g; g=f; f=e; e=d+t1; d=cc; cc=b; b=a; a=t1+t2;
    }
    c->state[0]+=a; c->state[1]+=b; c->state[2]+=cc; c->state[3]+=d; c->state[4]+=e; c->state[5]+=f; c->state[6]+=g; c->state[7]+=h;
}
static void shaInit(Sha256Ctx* c) {
    c->datalen = 0; c->bitlen = 0;
    c->state[0]=0x6a09e667; c->state[1]=0xbb67ae85; c->state[2]=0x3c6ef372; c->state[3]=0xa54ff53a;
    c->state[4]=0x510e527f; c->state[5]=0x9b05688c; c->state[6]=0x1f83d9ab; c->state[7]=0x5be0cd19;
}
static void shaUpdate(Sha256Ctx* c, const uint8_t data[], size_t len) {
    for (size_t i = 0; i < len; i++) {
        c->data[c->datalen] = data[i];
        c->datalen++;
        if (c->datalen == 64) { shaTransform(c, c->data); c->bitlen += 512; c->datalen = 0; }
    }
}
static void shaFinal(Sha256Ctx* c, uint8_t hash[]) {
    uint32_t i = c->datalen;
    if (c->datalen < 56) { c->data[i++] = 0x80; while (i < 56) c->data[i++] = 0x00; }
    else { c->data[i++] = 0x80; while (i < 64) c->data[i++] = 0x00; shaTransform(c, c->data); memset(c->data, 0, 56); }
    c->bitlen += (uint64_t)c->datalen * 8;
    c->data[63] = (uint8_t)c->bitlen; c->data[62] = (uint8_t)(c->bitlen >> 8);
    c->data[61] = (uint8_t)(c->bitlen >> 16); c->data[60] = (uint8_t)(c->bitlen >> 24);
    c->data[59] = (uint8_t)(c->bitlen >> 32); c->data[58] = (uint8_t)(c->bitlen >> 40);
    c->data[57] = (uint8_t)(c->bitlen >> 48); c->data[56] = (uint8_t)(c->bitlen >> 56);
    shaTransform(c, c->data);
    for (int j = 0; j < 4; j++) for (int k = 0; k < 8; k++) hash[k*4+j] = (uint8_t)((c->state[k] >> (24 - j*8)) & 0xff);
}
static bool sha256FileHex(const char* path, char* outHex, size_t outSize) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    Sha256Ctx c; shaInit(&c);
    uint8_t buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) shaUpdate(&c, buf, n);
    fclose(f);
    uint8_t hash[32]; shaFinal(&c, hash);
    static const char* hex = "0123456789abcdef";
    for (int i = 0; i < 32 && (size_t)(i*2+1) < outSize; i++) { outHex[i*2] = hex[(hash[i] >> 4) & 0xf]; outHex[i*2+1] = hex[hash[i] & 0xf]; }
    outHex[64] = 0;
    return true;
}

/* ----------------------------------------------------------------- WinHTTP */
typedef void (*ProgressCb)(void* ctx, int percent);
static bool httpGetToFile(const char* urlIn, const char* outPath, ProgressCb cb, void* cbCtx,
                          unsigned long long* outBytes) {
    char url[4096];
    strncpy(url, urlIn, sizeof(url) - 1); url[sizeof(url) - 1] = 0;
    HINTERNET hSession = WinHttpOpen(L"NeonVelocityLauncher/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;
    bool ok = false;
    FILE* f = NULL;
    for (int redirects = 0; redirects <= 8 && !ok; redirects++) {
        bool isHttps = ciStartsWith(url, "https://");
        const char* hostStart = strstr(url, "://");
        if (!hostStart) break;
        hostStart += 3;
        const char* pathStart = strchr(hostStart, '/');
        char host[512];
        size_t hostLen = pathStart ? (size_t)(pathStart - hostStart) : strlen(hostStart);
        if (hostLen >= sizeof(host)) hostLen = sizeof(host) - 1;
        memcpy(host, hostStart, hostLen); host[hostLen] = 0;
        /* strip :port from host if present */
        char* colon = strrchr(host, ':');
        INTERNET_PORT port = (INTERNET_PORT)(isHttps ? 443 : 80);
        if (colon && strchr(colon + 1, '/') == NULL) { port = (INTERNET_PORT)atoi(colon + 1); *colon = 0; }
        const char* reqPath = pathStart ? pathStart : "/";

        wchar_t* wHost = toWide(host);
        wchar_t* wPath = toWide(reqPath);
        HINTERNET hConnect = WinHttpConnect(hSession, wHost, port, 0);
        free(wHost);
        if (!hConnect) { free(wPath); break; }
        HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", wPath, NULL,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            isHttps ? WINHTTP_FLAG_SECURE : 0);
        free(wPath);
        if (!hReq) { WinHttpCloseHandle(hConnect); break; }
        WinHttpSetTimeouts(hReq, 15000, 30000, 30000, 60000);
        if (!WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(hReq, NULL)) {
            WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConnect); break;
        }
        DWORD status = 0, statusSize = sizeof(status);
        if (!WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                                 WINHTTP_NO_HEADER_INDEX)) {
            WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConnect); break;
        }
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            wchar_t locBuf[4096]; DWORD locSize = sizeof(locBuf);
            if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                    locBuf, &locSize, WINHTTP_NO_HEADER_INDEX)) {
                char* locA = (char*)malloc(locSize * 4 + 4);
                WideCharToMultiByte(CP_UTF8, 0, locBuf, -1, locA, (int)(locSize * 4), NULL, NULL);
                if (locA[0] == '/') {
                    /* relative redirect: rebuild absolute */
                    char rebuilt[4096];
                    snprintf(rebuilt, sizeof(rebuilt), "%s://%s%s", isHttps ? "https" : "http", host, locA);
                    strncpy(url, rebuilt, sizeof(url) - 1); url[sizeof(url) - 1] = 0;
                } else {
                    strncpy(url, locA, sizeof(url) - 1); url[sizeof(url) - 1] = 0;
                }
                free(locA);
            }
            WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConnect);
            continue;
        }
        if (status != 200) { WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConnect); break; }

        DWORD clen = 0, clenSize = sizeof(clen);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &clen, &clenSize, WINHTTP_NO_HEADER_INDEX);
        f = fopen(outPath, "wb");
        if (!f) { WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConnect); break; }
        unsigned long long total = 0;
        int lastPct = -1;
        uint8_t buf[65536];
        bool streamOk = true;
        for (;;) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(hReq, &avail)) { streamOk = false; break; }
            if (avail == 0) break;
            DWORD toRead = avail < sizeof(buf) ? avail : (DWORD)sizeof(buf);
            DWORD readn = 0;
            if (!WinHttpReadData(hReq, buf, toRead, &readn) || readn == 0) { if (!readn) break; streamOk = false; break; }
            if (fwrite(buf, 1, readn, f) != readn) { streamOk = false; break; }
            total += readn;
            if (cb && clen > 0) {
                int pct = (int)((total * 100ULL) / clen);
                if (pct != lastPct) { lastPct = pct; cb(cbCtx, pct); }
            }
        }
        fclose(f); f = NULL;
        WinHttpCloseHandle(hReq); WinHttpCloseHandle(hConnect);
        if (streamOk) { ok = true; if (outBytes) *outBytes = total; }
        break;
    }
    WinHttpCloseHandle(hSession);
    return ok;
}

/* ------------------------------------------------------------- game paths */
static bool findGameExeIn(const char* rootDir, char* out, size_t outSize) {
    static const char* rels[] = {
        "\\Binaries\\Win64\\" GAME_EXE_NAME,
        "\\Binaries\\" GAME_EXE_NAME,
        "\\" GAME_EXE_NAME,
        "\\Windows\\Binaries\\Win64\\" GAME_EXE_NAME,
        "\\Windows\\" GAME_EXE_NAME,
        NULL
    };
    for (int i = 0; rels[i]; i++) {
        char cand[MAX_PATH * 2];
        snprintf(cand, sizeof(cand), "%s%s", rootDir, rels[i]);
        if (fileExists(cand)) { strncpy(out, cand, outSize - 1); out[outSize - 1] = 0; return true; }
    }
    return false;
}

static void refreshInstalledState(void) {
    g_gameInstalled = findGameExeIn(g_installDir, g_gameExe, sizeof(g_gameExe));
    g_installedVer[0] = 0;
    char vpath[MAX_PATH * 2];
    snprintf(vpath, sizeof(vpath), "%s\\version.json", g_installDir);
    size_t len = 0;
    char* content = readWholeFile(vpath, &len);
    if (content) {
        jsonGetString(content, "version", g_installedVer, sizeof(g_installedVer));
        free(content);
    }
    if (g_gameInstalled && !g_installedVer[0]) strcpy(g_installedVer, "unknown");
}

static bool shellOp(int op, const char* from, const char* to) {
    char fromBuf[MAX_PATH * 2 + 2];
    char toBuf[MAX_PATH * 2 + 2];
    memset(fromBuf, 0, sizeof(fromBuf)); memset(toBuf, 0, sizeof(toBuf));
    strncpy(fromBuf, from, sizeof(fromBuf) - 2);
    if (to) strncpy(toBuf, to, sizeof(toBuf) - 2);
    SHFILEOPSTRUCTA fo;
    memset(&fo, 0, sizeof(fo));
    fo.hwnd = g_hwnd;
    fo.wFunc = op;
    fo.pFrom = fromBuf;
    fo.pTo = to ? toBuf : NULL;
    fo.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI;
    return SHFileOperationA(&fo) == 0;
}

static bool extractZipWithTar(const char* zipPath, const char* destDir) {
    CreateDirectoryA(destDir, NULL);
    char cmd[2048];
    snprintf(cmd, sizeof(cmd), "tar.exe -xf \"%s\" -C \"%s\"", zipPath, destDir);
    STARTUPINFOA si; memset(&si, 0, sizeof(si)); si.cb = sizeof(si);
    PROCESS_INFORMATION pi; memset(&pi, 0, sizeof(pi));
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
        return false;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code == 0;
}

/* ------------------------------------------------------------ UI plumbing */
static void postStatus(const char* msgA) {
    char* copy = (char*)malloc(strlen(msgA) + 1);
    strcpy(copy, msgA);
    PostMessageA(g_hwnd, WM_APP_STATUS, 0, (LPARAM)copy);
}
static void appendLogLine(const char* line) {
    size_t used = strlen(g_logBuf);
    if (used > 0) strncat(g_logBuf, "\r\n", sizeof(g_logBuf) - used - 1);
    strncat(g_logBuf, line, sizeof(g_logBuf) - strlen(g_logBuf) - 1);
    SetWindowTextA(g_hLog, g_logBuf);
    SendMessageA(g_hLog, EM_SETSEL, (WPARAM)strlen(g_logBuf), (LPARAM)strlen(g_logBuf));
}
static void dlProgress(void* ctx, int percent) {
    (void)ctx;
    PostMessageA(g_hwnd, WM_APP_PROGRESS, (WPARAM)percent, 0);
}

static bool fetchManifest(void) {
    if (!httpGetToFile(MANIFEST_URL, g_tmpJson, NULL, NULL, NULL)) return false;
    size_t len = 0;
    char* json = readWholeFile(g_tmpJson, &len);
    if (!json) return false;
    bool ok = jsonGetString(json, "version", g_latestVer, sizeof(g_latestVer));
    const char* plat = strstr(json, PLATFORM_KEY);
    if (ok && plat) {
        jsonGetString(plat, "url", g_dlUrl, sizeof(g_dlUrl));
        jsonGetString(plat, "sha256", g_sha256, sizeof(g_sha256));
        jsonGetNumber(plat, "size", &g_dlSize);
        ok = g_dlUrl[0] != 0;
    } else {
        ok = false;
    }
    free(json);
    return ok;
}

static DWORD WINAPI checkThread(LPVOID param) {
    (void)param;
    postStatus("Checking for updates...");
    bool ok = fetchManifest();
    if (!ok) {
        postStatus("Update check failed (offline?). You can still play.");
    } else {
        char buf[256];
        if (g_gameInstalled && versionCompare(g_latestVer, g_installedVer) > 0)
            snprintf(buf, sizeof(buf), "Update available: v%s", g_latestVer);
        else if (g_gameInstalled)
            snprintf(buf, sizeof(buf), "Up to date (v%s)", g_latestVer);
        else
            snprintf(buf, sizeof(buf), "Ready to download v%s", g_latestVer);
        postStatus(buf);
    }
    PostMessageA(g_hwnd, WM_APP_CHECKDONE, ok ? 1 : 0, 0);
    return 0;
}

static DWORD WINAPI downloadThread(LPVOID param) {
    (void)param;
    char buf[512];
    if (!g_latestVer[0]) {
        postStatus("Checking for updates...");
        if (!fetchManifest()) {
            postStatus("Could not reach the update server. Try again later.");
            PostMessageA(g_hwnd, WM_APP_DOWNDONE, 0, 0);
            return 0;
        }
    }
    snprintf(buf, sizeof(buf), "Downloading v%s (%llu MB)...", g_latestVer, g_dlSize / (1024 * 1024));
    postStatus(buf);
    unsigned long long bytes = 0;
    if (!httpGetToFile(g_dlUrl, g_zipPath, dlProgress, NULL, &bytes)) {
        postStatus("Download failed. Check your connection and try again.");
        PostMessageA(g_hwnd, WM_APP_PROGRESS, 100, 0);
        PostMessageA(g_hwnd, WM_APP_DOWNDONE, 0, 0);
        return 0;
    }
    postStatus("Verifying download (SHA-256)...");
    if (g_sha256[0] && !ciFind(g_sha256, "replace")) {
        char hex[130];
        if (!sha256FileHex(g_zipPath, hex, sizeof(hex)) || !ciStartsWith(hex, g_sha256) ||
            strlen(g_sha256) != 64 || !ciStartsWith(g_sha256, hex)) {
            postStatus("Checksum mismatch — download discarded. Please retry.");
            DeleteFileA(g_zipPath);
            PostMessageA(g_hwnd, WM_APP_DOWNDONE, 0, 0);
            return 0;
        }
        postStatus("Checksum verified.");
    }
    postStatus("Installing game files...");
    PostMessageA(g_hwnd, WM_APP_PROGRESS, 100, 0);
    if (fileExists(g_stageDir)) shellOp(FO_DELETE, g_stageDir, NULL);
    if (!extractZipWithTar(g_zipPath, g_stageDir)) {
        postStatus("Install failed: could not unpack the download (Windows 10+ tar required).");
        PostMessageA(g_hwnd, WM_APP_DOWNDONE, 0, 0);
        return 0;
    }
    DeleteFileA(g_zipPath);
    if (fileExists(g_backupDir)) shellOp(FO_DELETE, g_backupDir, NULL);
    bool hadOld = fileExists(g_installDir);
    if (hadOld && !shellOp(FO_MOVE, g_installDir, g_backupDir)) {
        postStatus("Install failed: could not back up the old version.");
        PostMessageA(g_hwnd, WM_APP_DOWNDONE, 0, 0);
        return 0;
    }
    if (!shellOp(FO_MOVE, g_stageDir, g_installDir)) {
        if (hadOld) shellOp(FO_MOVE, g_backupDir, g_installDir); /* rollback */
        postStatus("Install failed: could not place new files. Old version restored.");
        PostMessageA(g_hwnd, WM_APP_DOWNDONE, 0, 0);
        return 0;
    }
    if (hadOld) shellOp(FO_DELETE, g_backupDir, NULL);
    /* version.json */
    char vpath[MAX_PATH * 2];
    snprintf(vpath, sizeof(vpath), "%s\\version.json", g_installDir);
    FILE* vf = fopen(vpath, "wb");
    if (vf) { fprintf(vf, "{\r\n  \"version\": \"%s\",\r\n  \"exe\": \"%s\"\r\n}\r\n", g_latestVer, GAME_EXE_NAME); fclose(vf); }
    refreshInstalledState();
    snprintf(buf, sizeof(buf), "Neon Velocity v%s installed. Hit PLAY!", g_latestVer);
    postStatus(buf);
    Sleep(600);
    PostMessageA(g_hwnd, WM_APP_DOWNDONE, 1, 0);
    return 0;
}

static void startCheck(void) {
    if (g_busy) return;
    g_busy = true;
    HANDLE t = CreateThread(NULL, 0, checkThread, NULL, 0, NULL);
    if (t) CloseHandle(t); else g_busy = false;
}
static void startDownload(void) {
    if (g_busy) return;
    g_busy = true;
    SendMessageA(g_hBar, PBM_SETPOS, 0, 0);
    HANDLE t = CreateThread(NULL, 0, downloadThread, NULL, 0, NULL);
    if (t) CloseHandle(t); else g_busy = false;
}

static void refreshUI(void) {
    char buf[1024];
    if (g_gameInstalled && g_installedVer[0])
        snprintf(buf, sizeof(buf), "v%s", g_installedVer);
    else
        strcpy(buf, "not installed");
    SetWindowTextA(g_hVInst, buf);
    if (g_latestVer[0]) snprintf(buf, sizeof(buf), "v%s", g_latestVer); else strcpy(buf, "press Check");
    SetWindowTextA(g_hVLatest, buf);
    SetWindowTextA(g_hPath, g_installDir);
    bool hasUpdate = g_gameInstalled && g_latestVer[0] && versionCompare(g_latestVer, g_installedVer) > 0;
    ShowWindow(g_hUpdate, hasUpdate ? SW_SHOW : SW_HIDE);
    if (hasUpdate) {
        char ub[128];
        snprintf(ub, sizeof(ub), "UPDATE TO v%s", g_latestVer);
        SetWindowTextA(g_hUpdate, ub);
    }
    /* play caption is owner-drawn from this flag */
    InvalidateRect(g_hPlay, NULL, FALSE);
    EnableWindow(g_hPlay, !g_busy);
    EnableWindow(g_hCheck, !g_busy);
    EnableWindow(g_hUpdate, !g_busy);
    EnableWindow(g_hFolder, !g_busy);
}

static void launchGame(void) {
    if (!g_gameInstalled) { startDownload(); return; }
    char dir[MAX_PATH * 2];
    strncpy(dir, g_gameExe, sizeof(dir) - 1); dir[sizeof(dir) - 1] = 0;
    char* slash = strrchr(dir, '\\');
    if (slash) *slash = 0;
    HINSTANCE r = ShellExecuteA(g_hwnd, "open", g_gameExe, NULL, dir, SW_SHOW);
    if ((INT_PTR)r <= 32) {
        postStatus("Launch failed. Try reinstalling from the UPDATE button.");
    } else {
        postStatus("Game launched — see you in Vice District!");
        appendLogLine("Launched the game.");
    }
}

/* --------------------------------------------------------------- painting */
static void drawGradient(HDC hdc, const RECT* rc)
{
	HBRUSH bg = CreateSolidBrush(RGB(13, 14, 17));
	FillRect(hdc, rc, bg);
	DeleteObject(bg);
	HBRUSH line = CreateSolidBrush(RGB(36, 40, 49));
	RECT lr = { rc->left, rc->top + 112, rc->right, rc->top + 113 };
	FillRect(hdc, &lr, line);
	DeleteObject(line);
}

static void drawOwnerButton(DRAWITEMSTRUCT* dis, COLORREF top, COLORREF bottom, COLORREF border, COLORREF textCol) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    /* vertical two-stop gradient */
    int h = rc.bottom - rc.top;
    for (int y = 0; y < h; y += 3) {
        double t = (double)y / (double)(h > 1 ? h : 1);
        int r = (int)(GetRValue(top) + (GetRValue(bottom) - GetRValue(top)) * t);
        int g = (int)(GetGValue(top) + (GetGValue(bottom) - GetGValue(top)) * t);
        int b = (int)(GetBValue(top) + (GetBValue(bottom) - GetBValue(top)) * t);
        HBRUSH br = CreateSolidBrush(RGB(r, g, b));
        RECT band = { rc.left, rc.top + y, rc.right, rc.top + y + 3 };
        FillRect(hdc, &band, br);
        DeleteObject(br);
    }
    HPEN pen = CreatePen(PS_SOLID, 2, border);
    HBRUSH hollow = (HBRUSH)GetStockObject(NULL_BRUSH);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, hollow);
    RoundRect(hdc, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1, 10, 10);
    SelectObject(hdc, op); SelectObject(hdc, ob);
    DeleteObject(pen);
    char textBuf[256];
    GetWindowTextA(dis->CtlID == IDC_PLAY ? g_hPlay : (dis->CtlID == IDC_UPDATE ? g_hUpdate :
                   (dis->CtlID == IDC_CHECK ? g_hCheck : g_hFolder)), textBuf, sizeof(textBuf));
    if (dis->CtlID == IDC_PLAY && !textBuf[0])
        snprintf(textBuf, sizeof(textBuf), "%s", g_gameInstalled ? "PLAY" : "DOWNLOAD GAME");
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textCol);
    HFONT old = (HFONT)SelectObject(hdc, g_uiFont);
    RECT trc = rc; if (dis->itemState & ODS_SELECTED) OffsetRect(&trc, 1, 1);
    DrawTextA(hdc, textBuf, -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, old);
    if (dis->itemState & ODS_FOCUS) DrawFocusRect(hdc, &rc);
}

/* ------------------------------------------------------------------- main */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_PLAY) launchGame();
        else if (id == IDC_UPDATE) startDownload();
        else if (id == IDC_CHECK) startCheck();
        else if (id == IDC_FOLDER) {
            CreateDirectoryA(g_installDir, NULL);
            ShellExecuteA(hwnd, "open", g_installDir, NULL, NULL, SW_SHOW);
        }
        return 0;
    }
    case WM_APP_PROGRESS: {
        SendMessageA(g_hBar, PBM_SETPOS, wp, 0);
        return 0;
    }
    case WM_APP_STATUS: {
        char* m = (char*)lp;
        SetWindowTextA(g_hStatus, m);
        appendLogLine(m);
        free(m);
        return 0;
    }
    case WM_APP_CHECKDONE: {
        g_busy = false;
        refreshUI();
        return 0;
    }
    case WM_APP_DOWNDONE: {
        g_busy = false;
        if (wp == 1) {
            g_gameInstalled = findGameExeIn(g_installDir, g_gameExe, sizeof(g_gameExe));
            strcpy(g_installedVer, g_latestVer);
            appendLogLine("Update installed successfully.");
        }
        SendMessageA(g_hBar, PBM_SETPOS, wp == 1 ? 100 : 0, 0);
        refreshUI();
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lp;
        if (dis->CtlID == IDC_PLAY) {
            if (g_gameInstalled && !g_busy)
                drawOwnerButton(dis, RGB(38,140,70), RGB(38,140,70), RGB(52,168,90), RGB(255,255,255));
            else
                drawOwnerButton(dis, RGB(47,111,237), RGB(47,111,237), RGB(76,141,255), RGB(255,255,255));
        } else if (dis->CtlID == IDC_UPDATE) {
            drawOwnerButton(dis, RGB(47,111,237), RGB(47,111,237), RGB(76,141,255), RGB(255,255,255));
        } else {
            drawOwnerButton(dis, RGB(29,32,41), RGB(29,32,41), RGB(47,52,66), RGB(226,230,238));
        }
        return TRUE;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        int id = GetDlgCtrlID((HWND)lp);
        SetBkMode(hdc, TRANSPARENT);
        if (id == 2001) SetTextColor(hdc, RGB(242,244,248));
        else if (id == 2002) SetTextColor(hdc, RGB(110,168,255));
        else if (id == IDC_VINST || id == IDC_VLATEST) SetTextColor(hdc, RGB(110,168,255));
        else if (id == IDC_STATUS) SetTextColor(hdc, RGB(242,244,248));
        else if (id == IDC_PATH) SetTextColor(hdc, RGB(138,145,158));
        else if (id >= 2000) SetTextColor(hdc, RGB(138,145,158));
        else SetTextColor(hdc, RGB(212,216,224));
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, RGB(176,186,203));
        SetBkColor(hdc, RGB(15,16,19));
        return (LRESULT)CreateSolidBrush(RGB(15,16,19));
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        drawGradient(hdc, &rc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1; /* we paint everything in WM_PAINT */
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static HWND mkStatic(const char* text, int x, int y, int w, int h, int id, HFONT font) {
    HWND c = CreateWindowExA(0, "STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, g_hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
    if (font) SendMessageA(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}
static HWND mkButton(const char* text, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExA(0, "BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, x, y, w, h, g_hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)g_uiFont, TRUE);
    return c;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    (void)hPrev; (void)lpCmd;
    /* paths */
    char exePath[MAX_PATH * 2];
    GetModuleFileNameA(NULL, exePath, sizeof(exePath));
    strncpy(g_exeDir, exePath, sizeof(g_exeDir) - 1); g_exeDir[sizeof(g_exeDir) - 1] = 0;
    char* slash = strrchr(g_exeDir, '\\');
    if (slash) *slash = 0;
    snprintf(g_installDir, sizeof(g_installDir), "%s\\NeonVelocityGame", g_exeDir);
    snprintf(g_stageDir, sizeof(g_stageDir), "%s.new", g_installDir);
    snprintf(g_backupDir, sizeof(g_backupDir), "%s.old", g_installDir);
    snprintf(g_zipPath, sizeof(g_zipPath), "%s\\NeonVelocity-update.zip", g_exeDir);
    snprintf(g_tmpJson, sizeof(g_tmpJson), "%s\\.nv-manifest.json", g_exeDir);
    refreshInstalledState();

    INITCOMMONCONTROLSEX icc; memset(&icc, 0, sizeof(icc));
    icc.dwSize = sizeof(icc); icc.dwICC = ICC_PROGRESS_CLASS;
    InitCommonControlsEx(&icc);

    WNDCLASSA wc; memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "NeonVelocityLauncherWin32";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassA(&wc);

    int width = 640, height = 780;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    g_hwnd = CreateWindowExA(WS_EX_APPWINDOW, wc.lpszClassName, "NEON VELOCITY — Launcher",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        sx, sy, width, height, NULL, NULL, hInst, NULL);
    if (!g_hwnd) return 1;

    g_titleFont = CreateFontA(-44, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
    g_subFont = CreateFontA(-15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
    g_uiFont = CreateFontA(-19, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
    g_smallFont = CreateFontA(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");

    /* title */
    HWND t1 = mkStatic("NEON", 28, 20, 160, 56, 2001, g_titleFont);
    HWND t2 = mkStatic("VELOCITY", 184, 20, 300, 56, 2002, g_titleFont);
    SendMessageA(t1, WM_CTLCOLORSTATIC, 0, 0); /* no-op keep compiler quiet about unused pattern */
    mkStatic("L A U N C H E R", 30, 82, 300, 22, 2003, g_subFont);
    HWND ver = mkStatic("v" APP_VERSION, 452, 84, 160, 22, 2004, g_subFont);
    (void)ver;
    /* version cards as static labels (colors via WM_CTLCOLORSTATIC default white) */
    mkStatic("INSTALLED", 30, 122, 170, 20, 2005, g_subFont);
    mkStatic("LATEST", 220, 122, 170, 20, 2006, g_subFont);
    mkStatic("INSTALL FOLDER", 410, 122, 200, 20, 2007, g_subFont);
    g_hVInst = mkStatic("not installed", 30, 144, 170, 26, IDC_VINST, g_uiFont);
    g_hVLatest = mkStatic("press Check", 220, 144, 170, 26, IDC_VLATEST, g_uiFont);
    g_hPath = mkStatic(g_installDir, 410, 144, 200, 44, IDC_PATH, g_smallFont);

    g_hPlay = mkButton(g_gameInstalled ? "PLAY" : "DOWNLOAD GAME", 28, 200, 360, 64, IDC_PLAY);
    g_hUpdate = mkButton("UPDATE", 404, 200, 208, 64, IDC_UPDATE);
    ShowWindow(g_hUpdate, SW_HIDE);
    g_hCheck = mkButton("CHECK FOR UPDATES", 28, 278, 190, 44, IDC_CHECK);
    g_hFolder = mkButton("OPEN FOLDER", 232, 278, 156, 44, IDC_FOLDER);

    g_hBar = CreateWindowExA(0, "msctls_progress32", "", WS_CHILD | WS_VISIBLE, 404, 284, 208, 26,
        g_hwnd, (HMENU)(INT_PTR)IDC_BAR, NULL, NULL);
    SendMessageA(g_hBar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    SendMessageA(g_hBar, PBM_SETBKCOLOR, 0, RGB(29,32,41));
    SendMessageA(g_hBar, PBM_SETBARCOLOR, 0, RGB(47,111,237));

    g_hStatus = mkStatic("Ready", 28, 338, 584, 24, IDC_STATUS, g_uiFont);
    g_hLog = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        28, 370, 584, 300, g_hwnd, (HMENU)(INT_PTR)IDC_LOG, NULL, NULL);
    SendMessageA(g_hLog, WM_SETFONT, (WPARAM)g_smallFont, TRUE);

    mkStatic("Auto-updates from github.com/sahajiscoding/coolgameinrust  •  game installs next to this .exe",
        28, 690, 584, 20, 2008, g_smallFont);

    ShowWindow(g_hwnd, nShow);
    UpdateWindow(g_hwnd);
    refreshUI();
    appendLogLine("NEON VELOCITY launcher ready.");
    if (g_gameInstalled)
        appendLogLine("Game found locally.");
    else
        appendLogLine("Game not installed yet — press DOWNLOAD GAME.");
    startCheck();

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}
