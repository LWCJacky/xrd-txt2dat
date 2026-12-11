#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

#include "core.h"

#define APP_TITLE L"XRD txt → dat 轉換工具"
#define PATH_CCH 2048
#define MAX_FILE_BYTES (256u * 1024u * 1024u)

enum {
    IDC_LIST = 101, IDC_ADDF, IDC_ADDD, IDC_REMOVE, IDC_CLEAR,
    IDC_DAT, IDC_XY, IDC_FORCE, IDC_OUT, IDC_BROWSE, IDC_GO, IDC_LOG
};

static HWND hMain, hLbl1, hList, hAddF, hAddD, hRem, hClr, hLblFmt, hDat, hXy,
            hForce, hLblOut, hOut, hBrowse, hGo, hLog;
static HFONT hFont;
static int g_dpi = 96;

static int S(int v) { return MulDiv(v, g_dpi, 96); }

static void appendf(wchar_t *buf, size_t cch, const wchar_t *fmt, ...)
{
    size_t used = wcslen(buf);
    va_list ap;
    if (used + 1 >= cch) return;
    va_start(ap, fmt);
    _vsnwprintf(buf + used, cch - used - 1, fmt, ap);
    va_end(ap);
    buf[cch - 1] = 0;
}

static const wchar_t *base_name(const wchar_t *path)
{
    const wchar_t *b = path, *p;
    for (p = path; *p; p++)
        if (*p == L'\\' || *p == L'/') b = p + 1;
    return b;
}

static int file_exists(const wchar_t *p)
{
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

static int convert_file(const wchar_t *src, const wchar_t *outdir, const wchar_t *ext,
                        BOOL force, wchar_t *msg, size_t cch)
{
    wchar_t dst[PATH_CCH], stem[PATH_CCH];
    const wchar_t *name = base_name(src);
    wchar_t *dot;
    FILE *f;
    long long len;
    unsigned char *buf;
    size_t n, i;
    xrd_result r;

    msg[0] = 0;
    wcsncpy(stem, name, PATH_CCH - 1);
    stem[PATH_CCH - 1] = 0;
    dot = wcsrchr(stem, L'.');
    if (dot && dot != stem) *dot = 0;

    dst[0] = 0;
    if (outdir && outdir[0]) {
        size_t l = wcslen(outdir);
        appendf(dst, PATH_CCH, L"%ls%ls%ls.%ls", outdir,
                (outdir[l - 1] == L'\\' || outdir[l - 1] == L'/') ? L"" : L"\\", stem, ext);
    } else {
        appendf(dst, PATH_CCH, L"%.*ls%ls.%ls", (int)(name - src), src, stem, ext);
    }

    if (_wcsicmp(dst, src) == 0) {
        appendf(msg, cch, L"[失敗] %ls：輸出檔會覆蓋原始檔，請改用其他輸出資料夾或格式\r\n", name);
        return 2;
    }
    if (file_exists(dst) && !force) {
        appendf(msg, cch, L"[略過] %ls 已存在（勾選「覆蓋已存在的檔案」可覆蓋）\r\n", base_name(dst));
        return 1;
    }

    f = _wfopen(src, L"rb");
    if (!f) {
        appendf(msg, cch, L"[失敗] %ls：無法開啟檔案\r\n", name);
        return 2;
    }
    _fseeki64(f, 0, SEEK_END);
    len = _ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    if (len < 0 || len > (long long)MAX_FILE_BYTES) {
        fclose(f);
        appendf(msg, cch, L"[失敗] %ls：檔案太大，不像是圖譜檔\r\n", name);
        return 2;
    }
    buf = (unsigned char *)malloc((size_t)len + 2);
    if (!buf) {
        fclose(f);
        appendf(msg, cch, L"[失敗] %ls：記憶體不足\r\n", name);
        return 2;
    }
    n = fread(buf, 1, (size_t)len, f);
    fclose(f);
    n = xrd_normalize(buf, n);

    if (xrd_parse((const char *)buf, n, &r) != 0) {
        free(buf);
        appendf(msg, cch, L"[失敗] %ls：記憶體不足\r\n", name);
        return 2;
    }
    if (r.n < XRD_MIN_POINTS) {
        appendf(msg, cch, L"[失敗] %ls：只找到 %u 個資料點，不像是圖譜檔\r\n", name, (unsigned)r.n);
        free(r.pts);
        free(buf);
        return 2;
    }

    f = _wfopen(dst, L"wb");
    if (!f) {
        appendf(msg, cch, L"[失敗] %ls：無法寫入 %ls\r\n", name, dst);
        free(r.pts);
        free(buf);
        return 2;
    }
    for (i = 0; i < r.n; i++) {
        fwrite(r.pts[i].a, 1, (size_t)r.pts[i].alen, f);
        fputc(' ', f);
        fwrite(r.pts[i].b, 1, (size_t)r.pts[i].blen, f);
        fputc('\n', f);
    }
    if (fclose(f) != 0) {
        appendf(msg, cch, L"[失敗] %ls：寫入 %ls 時發生錯誤\r\n", name, dst);
        free(r.pts);
        free(buf);
        return 2;
    }

    appendf(msg, cch, L"[完成] %ls → %ls（%u 點，2θ %.*hs–%.*hs°", name, base_name(dst),
            (unsigned)r.n, r.pts[0].alen, r.pts[0].a, r.pts[r.n - 1].alen, r.pts[r.n - 1].a);
    if (r.anode[0]) appendf(msg, cch, L"，靶材 %hs", r.anode);
    if (r.alpha1[0]) appendf(msg, cch, L"，Kα1 %hs Å", r.alpha1);
    appendf(msg, cch, L"）\r\n");
    if (r.bad_order)
        appendf(msg, cch, L"       注意：2θ 不是嚴格遞增，請檢查原始檔\r\n");
    if (r.uneven_step)
        appendf(msg, cch, L"       注意：步距不固定（最小 %.4f、最大 %.4f）\r\n", r.step_min, r.step_max);
    if (r.negative)
        appendf(msg, cch, L"       注意：含有負的強度值\r\n");

    free(r.pts);
    free(buf);
    return 0;
}

typedef void (*path_cb)(const wchar_t *path, void *ctx);

static int for_each_txt(const wchar_t *dir, path_cb cb, void *ctx)
{
    wchar_t pat[PATH_CCH], full[PATH_CCH];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    int count = 0;
    size_t l = wcslen(dir);
    const wchar_t *sep = (l && (dir[l - 1] == L'\\' || dir[l - 1] == L'/')) ? L"" : L"\\";

    pat[0] = 0;
    appendf(pat, PATH_CCH, L"%ls%ls*.txt", dir, sep);
    h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        full[0] = 0;
        appendf(full, PATH_CCH, L"%ls%ls%ls", dir, sep, fd.cFileName);
        cb(full, ctx);
        count++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return count;
}

typedef struct {
    const wchar_t *outdir, *ext;
    BOOL force;
    int done, skipped, failed;
} cli_ctx;

static void cli_one(const wchar_t *path, void *ctx)
{
    cli_ctx *c = (cli_ctx *)ctx;
    wchar_t msg[4096];
    int rc = convert_file(path, c->outdir, c->ext, c->force, msg, 4096);
    if (rc == 0) c->done++; else if (rc == 1) c->skipped++; else c->failed++;
}

static int run_cli(int argc, wchar_t **argv)
{
    cli_ctx c = { NULL, L"dat", FALSE, 0, 0, 0 };
    int i;
    for (i = 2; i < argc; i++) {
        if (!wcscmp(argv[i], L"-e") && i + 1 < argc) {
            i++;
            c.ext = !_wcsicmp(argv[i], L"xy") ? L"xy" : L"dat";
        } else if (!wcscmp(argv[i], L"-o") && i + 1 < argc) {
            static wchar_t full[PATH_CCH];
            if (GetFullPathNameW(argv[++i], PATH_CCH, full, NULL)) {
                c.outdir = full;
                SHCreateDirectoryExW(NULL, full, NULL);
            }
        } else if (!wcscmp(argv[i], L"-f")) {
            c.force = TRUE;
        } else {
            DWORD a = GetFileAttributesW(argv[i]);
            if (a == INVALID_FILE_ATTRIBUTES) c.failed++;
            else if (a & FILE_ATTRIBUTE_DIRECTORY) for_each_txt(argv[i], cli_one, &c);
            else cli_one(argv[i], &c);
        }
    }
    return c.failed ? 1 : (c.done + c.skipped ? 0 : 1);
}

static void log_append(const wchar_t *text)
{
    int len = GetWindowTextLengthW(hLog);
    SendMessageW(hLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)text);
}

static void update_extent(const wchar_t *text)
{
    static int max_ext = 0;
    HDC dc;
    HFONT old;
    SIZE sz;
    if (!text) { max_ext = 0; SendMessageW(hList, LB_SETHORIZONTALEXTENT, 0, 0); return; }
    dc = GetDC(hList);
    old = (HFONT)SelectObject(dc, hFont);
    GetTextExtentPoint32W(dc, text, (int)wcslen(text), &sz);
    SelectObject(dc, old);
    ReleaseDC(hList, dc);
    if (sz.cx + S(12) > max_ext) {
        max_ext = sz.cx + S(12);
        SendMessageW(hList, LB_SETHORIZONTALEXTENT, (WPARAM)max_ext, 0);
    }
}

static void add_file(const wchar_t *path, void *ctx)
{
    (void)ctx;
    if (SendMessageW(hList, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)path) != LB_ERR) return;
    SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)path);
    update_extent(path);
}

static void add_path(const wchar_t *path)
{
    DWORD a = GetFileAttributesW(path);
    if (a == INVALID_FILE_ATTRIBUTES) return;
    if (a & FILE_ATTRIBUTE_DIRECTORY) {
        if (for_each_txt(path, add_file, NULL) == 0) {
            wchar_t msg[PATH_CCH + 64];
            msg[0] = 0;
            appendf(msg, PATH_CCH + 64, L"資料夾裡沒有 .txt 檔：%ls\r\n", path);
            log_append(msg);
        }
    } else {
        add_file(path, NULL);
    }
}

static BOOL pick_folder(HWND owner, const wchar_t *title, wchar_t *out)
{
    BROWSEINFOW bi;
    LPITEMIDLIST pidl;
    BOOL ok;
    ZeroMemory(&bi, sizeof bi);
    bi.hwndOwner = owner;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return FALSE;
    ok = SHGetPathFromIDListW(pidl, out);
    CoTaskMemFree(pidl);
    return ok;
}

static void on_add_files(void)
{
    enum { CCH = 65536 };
    wchar_t *buf = (wchar_t *)calloc(CCH, sizeof(wchar_t));
    OPENFILENAMEW ofn;
    if (!buf) return;
    ZeroMemory(&ofn, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = hMain;
    ofn.lpstrFilter = L"文字檔 (*.txt)\0*.txt\0所有檔案 (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = CCH;
    ofn.lpstrTitle = L"選擇要轉換的 txt 檔";
    ofn.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) {
        if (ofn.nFileOffset > 0 && buf[ofn.nFileOffset - 1] == 0) {
            const wchar_t *p = buf + wcslen(buf) + 1;
            for (; *p; p += wcslen(p) + 1) {
                wchar_t full[PATH_CCH];
                full[0] = 0;
                appendf(full, PATH_CCH, L"%ls\\%ls", buf, p);
                add_file(full, NULL);
            }
        } else {
            add_file(buf, NULL);
        }
    }
    free(buf);
}

static void on_remove(void)
{
    int n = (int)SendMessageW(hList, LB_GETSELCOUNT, 0, 0), i;
    int *sel;
    if (n <= 0) return;
    sel = (int *)malloc((size_t)n * sizeof(int));
    if (!sel) return;
    n = (int)SendMessageW(hList, LB_GETSELITEMS, (WPARAM)n, (LPARAM)sel);
    for (i = n - 1; i >= 0; i--) SendMessageW(hList, LB_DELETESTRING, (WPARAM)sel[i], 0);
    free(sel);
}

static void on_convert(void)
{
    int count = (int)SendMessageW(hList, LB_GETCOUNT, 0, 0), i;
    int done = 0, skipped = 0, failed = 0;
    wchar_t outdir[PATH_CCH], src[PATH_CCH], msg[4096];
    const wchar_t *ext = (SendMessageW(hXy, BM_GETCHECK, 0, 0) == BST_CHECKED) ? L"xy" : L"dat";
    BOOL force = SendMessageW(hForce, BM_GETCHECK, 0, 0) == BST_CHECKED;
    HCURSOR old;

    if (count <= 0) {
        MessageBoxW(hMain, L"請先加入要轉換的 txt 檔。\n可以按「加入檔案」，或直接把檔案、資料夾拖進視窗。",
                    APP_TITLE, MB_OK | MB_ICONINFORMATION);
        return;
    }
    GetWindowTextW(hOut, src, PATH_CCH);
    outdir[0] = 0;
    if (src[0] && !GetFullPathNameW(src, PATH_CCH, outdir, NULL)) {
        MessageBoxW(hMain, L"輸出資料夾的路徑無效。", APP_TITLE, MB_OK | MB_ICONWARNING);
        return;
    }
    if (outdir[0]) {
        int rc = SHCreateDirectoryExW(hMain, outdir, NULL);
        if (rc != ERROR_SUCCESS && rc != ERROR_ALREADY_EXISTS && rc != ERROR_FILE_EXISTS) {
            MessageBoxW(hMain, L"無法建立輸出資料夾，請確認路徑是否正確。", APP_TITLE, MB_OK | MB_ICONWARNING);
            return;
        }
    }

    EnableWindow(hGo, FALSE);
    old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    SetWindowTextW(hLog, L"");
    for (i = 0; i < count; i++) {
        int rc;
        if (SendMessageW(hList, LB_GETTEXTLEN, (WPARAM)i, 0) >= PATH_CCH) { failed++; continue; }
        SendMessageW(hList, LB_GETTEXT, (WPARAM)i, (LPARAM)src);
        rc = convert_file(src, outdir, ext, force, msg, 4096);
        if (rc == 0) done++; else if (rc == 1) skipped++; else failed++;
        log_append(msg);
        UpdateWindow(hLog);
    }
    msg[0] = 0;
    appendf(msg, 4096, L"\r\n轉換 %d 個、略過 %d 個、失敗 %d 個。\r\n", done, skipped, failed);
    log_append(msg);
    SetCursor(old);
    EnableWindow(hGo, TRUE);
}

static HWND mk(const wchar_t *cls, const wchar_t *text, DWORD style, DWORD ex, int id)
{
    HWND h = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10,
                             hMain, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
    return h;
}

static void create_controls(void)
{
    hLbl1 = mk(L"STATIC", L"要轉換的 txt 檔（可以直接把檔案或資料夾拖進這個視窗）", 0, 0, 0);
    hList = mk(L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | LBS_EXTENDEDSEL |
               LBS_NOINTEGRALHEIGHT | LBS_SORT | LBS_NOTIFY, WS_EX_CLIENTEDGE, IDC_LIST);
    hAddF = mk(L"BUTTON", L"加入檔案…", WS_TABSTOP, 0, IDC_ADDF);
    hAddD = mk(L"BUTTON", L"加入資料夾…", WS_TABSTOP, 0, IDC_ADDD);
    hRem = mk(L"BUTTON", L"移除選取", WS_TABSTOP, 0, IDC_REMOVE);
    hClr = mk(L"BUTTON", L"清除清單", WS_TABSTOP, 0, IDC_CLEAR);
    hLblFmt = mk(L"STATIC", L"輸出格式：", 0, 0, 0);
    hDat = mk(L"BUTTON", L".dat", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, 0, IDC_DAT);
    hXy = mk(L"BUTTON", L".xy", BS_AUTORADIOBUTTON, 0, IDC_XY);
    hForce = mk(L"BUTTON", L"覆蓋已存在的檔案", WS_TABSTOP | WS_GROUP | BS_AUTOCHECKBOX, 0, IDC_FORCE);
    hLblOut = mk(L"STATIC", L"輸出資料夾：", 0, 0, 0);
    hOut = mk(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, IDC_OUT);
    hBrowse = mk(L"BUTTON", L"瀏覽…", WS_TABSTOP, 0, IDC_BROWSE);
    hGo = mk(L"BUTTON", L"開始轉換", WS_TABSTOP | BS_DEFPUSHBUTTON, 0, IDC_GO);
    hLog = mk(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
              WS_EX_CLIENTEDGE, IDC_LOG);
    SendMessageW(hDat, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(hOut, EM_SETCUEBANNER, TRUE, (LPARAM)L"留空 = 存在原始檔旁邊");
    SetWindowTextW(hLog,
        L"把 XRD 儀器匯出的 txt 轉成 QualX 可匯入的雙欄檔（2θ 強度）。\r\n"
        L"支援 Bruker RAW4 匯出檔，以及一般的雙欄文字檔。原始 txt 不會被修改。\r\n");
}

static void layout(void)
{
    RECT rc;
    int w, h, m = S(12), bw = S(120), bh = S(28), rowh = S(24), gap = S(6);
    int y, avail, listH, minList, lx = S(96);
    GetClientRect(hMain, &rc);
    w = rc.right;
    h = rc.bottom;

    y = m;
    MoveWindow(hLbl1, m, y, w - 2 * m, S(18), TRUE);
    y += S(24);

    avail = h - y - (S(8) + rowh + S(8) + rowh + S(12) + S(36) + S(10) + m);
    minList = 4 * bh + 3 * gap;
    listH = avail * 45 / 100;
    if (listH < minList) listH = minList;

    MoveWindow(hList, m, y, w - 3 * m - bw, listH, TRUE);
    MoveWindow(hAddF, w - m - bw, y, bw, bh, TRUE);
    MoveWindow(hAddD, w - m - bw, y + (bh + gap), bw, bh, TRUE);
    MoveWindow(hRem, w - m - bw, y + 2 * (bh + gap), bw, bh, TRUE);
    MoveWindow(hClr, w - m - bw, y + 3 * (bh + gap), bw, bh, TRUE);
    y += listH + S(8);

    MoveWindow(hLblFmt, m, y + S(3), lx - S(4), rowh, TRUE);
    MoveWindow(hDat, m + lx, y, S(64), rowh, TRUE);
    MoveWindow(hXy, m + lx + S(70), y, S(64), rowh, TRUE);
    MoveWindow(hForce, m + lx + S(160), y, S(220), rowh, TRUE);
    y += rowh + S(8);

    MoveWindow(hLblOut, m, y + S(3), lx - S(4), rowh, TRUE);
    MoveWindow(hOut, m + lx, y, w - 2 * m - lx - bw - S(8), rowh, TRUE);
    MoveWindow(hBrowse, w - m - bw, y - S(2), bw, bh, TRUE);
    y += rowh + S(12);

    MoveWindow(hGo, m, y, w - 2 * m, S(36), TRUE);
    y += S(36) + S(10);

    MoveWindow(hLog, m, y, w - 2 * m, (h - y - m > S(40)) ? h - y - m : S(40), TRUE);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        hMain = hwnd;
        create_controls();
        DragAcceptFiles(hwnd, TRUE);
        return 0;
    case WM_SIZE:
        layout();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mi = (MINMAXINFO *)lp;
        mi->ptMinTrackSize.x = S(620);
        mi->ptMinTrackSize.y = S(480);
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        UINT n = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0), i;
        wchar_t path[PATH_CCH];
        for (i = 0; i < n; i++)
            if (DragQueryFileW(drop, i, path, PATH_CCH)) add_path(path);
        DragFinish(drop);
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_ADDF: on_add_files(); return 0;
        case IDC_ADDD: {
            wchar_t dir[MAX_PATH];
            if (pick_folder(hwnd, L"選擇含有 txt 檔的資料夾", dir)) add_path(dir);
            return 0;
        }
        case IDC_REMOVE: on_remove(); return 0;
        case IDC_CLEAR:
            SendMessageW(hList, LB_RESETCONTENT, 0, 0);
            update_extent(NULL);
            return 0;
        case IDC_BROWSE: {
            wchar_t dir[MAX_PATH];
            if (pick_folder(hwnd, L"選擇輸出資料夾", dir)) SetWindowTextW(hOut, dir);
            return 0;
        }
        case IDC_GO: on_convert(); return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    WNDCLASSEXW wc;
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES };
    NONCLIENTMETRICSW ncm;
    HDC dc;
    MSG msg;
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    (void)prev; (void)cmd;

    if (argv && argc >= 2 && !wcscmp(argv[1], L"--cli"))
        return run_cli(argc, argv);

    OleInitialize(NULL);
    InitCommonControlsEx(&icc);

    dc = GetDC(NULL);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);

    ZeroMemory(&ncm, sizeof ncm);
    ncm.cbSize = sizeof ncm;
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0))
        hFont = CreateFontIndirectW(&ncm.lfMessageFont);
    else
        hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    ZeroMemory(&wc, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"XrdTxt2DatWindow";
    if (!RegisterClassExW(&wc)) return 1;

    hMain = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, APP_TITLE,
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                            S(760), S(600), NULL, NULL, inst, NULL);
    if (!hMain) return 1;
    ShowWindow(hMain, show);
    UpdateWindow(hMain);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    OleUninitialize();
    return (int)msg.wParam;
}
