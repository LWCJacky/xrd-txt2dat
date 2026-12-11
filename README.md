# xrd-txt2dat

把 XRD 儀器匯出的 txt 轉成雙欄的 `.dat` / `.xy`（每行 `2θ 強度`，空格分開），讓 [QualX](https://github.com/ccorrado71/qualx3) 這類相鑑定軟體可以直接匯入。

Convert XRD text exports (Bruker RAW4 `.txt`, or any two-column text) into plain two-column `.dat` / `.xy` files that phase-identification software such as QualX can import.

提供兩種用法，轉換規則完全相同：

- **Windows 圖形介面**：單一 exe，不用安裝，支援拖放。
- **Python 命令列**：只用標準函式庫，macOS / Linux / Windows 都能跑。

## 為什麼需要它

Bruker 儀器匯出的 txt 不是單純的雙欄資料。檔案前面有一百多行儀器設定，資料在 `[Data]` 之後，而且用逗號分隔：

```
;RAW4.00
[RawHeader]
...
[Data]
     Angle,       PSD,
   20.0000,        80,
   20.0200,        85,
```

轉換後只留下資料本身：

```
20.0000 80
20.0200 85
```

## 下載

到 [Releases](../../releases) 下載對應電腦處理器的版本（Windows 10 / 11）：

| 檔案 | 適用 |
|---|---|
| `XRD_txt2dat-x64.exe` | Intel / AMD 處理器的 64 位元 Windows，大多數電腦用這個 |
| `XRD_txt2dat-arm64.exe` | ARM 處理器的 Windows，例如 Snapdragon 筆電，或 Apple 晶片 Mac 上的虛擬機 |

不確定的話選 x64 版，ARM 版 Windows 11 也能透過模擬執行它。

執行檔沒有數位簽章，第一次開啟時 Windows SmartScreen 可能會警告，按「其他資訊 → 仍要執行」。

## 圖形介面

### 1. 開啟程式

下載後直接點兩下開啟，不用安裝。

![剛開啟的視窗](docs/images/gui-1-empty.png)

### 2. 加入要轉換的檔案

按「加入檔案…」或「加入資料夾…」，也可以把 txt 檔、資料夾直接拖進視窗。加錯的檔案可以選取後按「移除選取」。

![加入三個 txt 檔之後](docs/images/gui-2-added.png)

### 3. 選擇輸出方式

- **輸出格式**：`.dat` 或 `.xy`，內容相同，只有副檔名不同。
- **輸出資料夾**：留空就存在原始檔旁邊，也可以按「瀏覽…」指定其他資料夾。
- **覆蓋已存在的檔案**：預設會略過已經存在的輸出檔，勾選後才會覆蓋。

### 4. 開始轉換

按「開始轉換」。下方會列出每個檔案的點數、2θ 範圍，以及標頭裡的靶材和 Kα1 波長，最後一行是成功、略過、失敗的數量。

![轉換完成](docs/images/gui-3-done.png)

### 5. 在 QualX 開啟

在 QualX 選 File → Import Diffraction Pattern，開啟轉好的 `.dat` 或 `.xy`。波長請依照上一步顯示的靶材設定，例如 Cu 靶選 Cu-Kα1（1.5406 Å）。

## Python 命令列

需要 Python 3.8 以上，不必安裝任何套件。

```bash
python3 xrd_txt2dat.py data/               # 轉換資料夾內所有 .txt
python3 xrd_txt2dat.py a.txt b.txt         # 轉換指定檔案
python3 xrd_txt2dat.py data/ -e xy         # 輸出 .xy 而不是 .dat
python3 xrd_txt2dat.py data/ -o converted  # 輸出到別的資料夾
python3 xrd_txt2dat.py data/ -f            # 覆蓋已存在的輸出檔
```

## 轉換規則

- 檔案裡有 `[Data]` 行時，從最後一個 `[Data]` 之後開始讀；沒有就從頭讀。
- 一行的前兩個欄位都是數字才算資料，分隔符號可以是逗號、分號、空格或 Tab。標題列會自動跳過。
- 數字保留原始檔的寫法，不重新格式化。
- 少於 10 個資料點的檔案視為不是圖譜，不會產生輸出。
- 原始檔不會被修改。
- 轉換後會檢查並提醒：2θ 沒有遞增、步距不固定、出現負的強度值。

## 支援的輸入

| 格式 | 狀態 |
|---|---|
| Bruker RAW4 文字匯出（`;RAW4.00`） | 已用實際量測檔測試 |
| 一般雙欄文字檔（逗號、分號、空格、Tab） | 支援 |
| 其他廠牌的匯出格式 | 只要資料是「角度、強度」兩欄就能讀，但沒有逐一測試 |

輸出的雙欄 `.dat` 與 `.xy` 已在 QualX 1.1.0 實測可以匯入。

## 範例

`examples/synthetic_raw4.txt` 是**合成的**假圖譜，只是格式和 RAW4 匯出檔相同，數值不是真實量測。`examples/synthetic_raw4.dat` 是它的預期輸出。

```bash
sh tests/run_tests.sh
```

這個腳本會確認 Python 版和 C 核心對範例檔產生完全相同的輸出。

## 從原始碼編譯 Windows 執行檔

GUI 是用 C 寫的原生 Win32 程式，可以在 macOS 或 Linux 上交叉編譯。x64 版用 mingw-w64，ARM64 版用 Zig：

```bash
brew install mingw-w64 zig   # macOS；Linux 請用發行版的套件管理工具安裝
sh gui/build.sh              # 產生 XRD_txt2dat-x64.exe 和 XRD_txt2dat-arm64.exe
sh gui/build.sh x64          # 只編譯 x64 版
sh gui/build.sh arm64        # 只編譯 ARM64 版
```

| 檔案 | 內容 |
|---|---|
| `gui/core.h` | 解析邏輯，純 C、不依賴作業系統 |
| `gui/main.c` | Win32 介面，以及 `--cli` 命令列模式 |
| `gui/test_core.c` | 在非 Windows 平台測試 `core.h` 的小程式 |

## 授權

[MIT](LICENSE)
