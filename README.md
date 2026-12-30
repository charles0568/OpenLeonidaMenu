# OpenLeonidaMenu 中文版

[English](README.en.md)

給已破解 PS5 用的 **Miami Simulator 6** 故事模式遊戲內選單，介面是中文。它會載入到執行中的遊戲裡，並用遊戲自己的字型和圖示畫出選單。

這是 [jamesst20/OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu) 的非官方中文分支。選單功能都來自原作者，這裡加上了繁體中文和簡體中文介面。

![主選單、載具頁和世界頁（圖片是英文原版）](menu/docs/menu.png)

- **對應原版：** v0.7.0 完整選單
- **支援：** `PPSA01547` 和 `PPSA38500`（遊戲版本 `01.002.001`、`01.003.001`），以及 `PPSA29660`（只有 `01.003.001`）
- **授權：** MIT，見 `LICENSE`

> 只用在你自己的主機和遊戲，而且只在單人模式使用。請先備份故事存檔：現金、數值等選項會改到遊戲存檔裡的內容。

## 安裝

1. 把遊戲語言設成中文。遊戲只會載入目前語言的字型，設成其他語言時，中文會變成方塊。
2. 取得中文版的 `.elf`，或照下面的「編譯」自己做一個。
3. 把 `.elf` 送到 PS5 的 port 9021。不用先執行 ps5debug。
4. 進入故事模式，按 **R3 + 方向鍵右**打開選單。

遊戲開啟前或遊玩中都可以送。畫面會跳通知，表示它正在執行；進入故事模式後，遊戲會提示用哪些按鍵打開選單。紀錄檔和設定放在主機的 `/data/openleonida/`。

原版 README 裡的 PS5 Payload Manager 網址裝到的是英文原版，不是這個中文版。

## 切換語言

到主選單的「設定」，第一列就是「Language / 語言」，可以選繁體中文、简体中文或 English。請選跟遊戲語言相同的字體。

車名也是中文：多數沿用 GTA5 的中文譯名，其他參考網路資料或由本專案翻譯。`BMX`、`FR36` 這類純型號不翻。

槍名、人名、店名和地名大多保留英文，零件、服裝，以及車子的塗裝和任務外觀名稱也是。

## 功能

| 選單 | 內容 |
|---|---|
| 玩家 | 無敵、血量、消耗品、移動、飛行、能力、力場、身體和臉型、服裝、換成其他角色 |
| 數值 | 現金、銀行、感情，以及 Jason 和 Lucia 的檔案與體能 |
| 通緝等級 | 設定、清除或凍結通緝等級，以及警察的反應 |
| 載具 | 生成載具（也有遊戲做好的外觀）；像在車廠一樣裝上合用的零件並儲存；烤漆、操控、駕駛、防護、拖車 |
| 傳送 | 導航點、許多地點、隱藏地圖，以及自己儲存的地點 |
| 武器 | 給武器、彈藥、自動瞄準、特殊子彈和好玩的槍 |
| 世界 | 天氣、時間、重力、交通、混亂和僵屍 |
| 物件編輯器 | 放置物件、人和動物 |
| 保鏢 | 有隊形和武器的保鏢、攻擊者和寵物 |
| 動作、粒子特效 | 播放動作和特效 |
| 雜項 | HUD、鏡頭和畫面效果 |
| 設定 | 語言、主題（[也可以自己做](base/docs/THEMES.zh-TW.md)）、顏色和字型、選單的大小與位置、顯示內容、熱鍵、快速輪盤、打開選單的按鍵 |

載具、武器這類長清單，會顯示目前選項的圖片。

## 操作

| 按鍵 | 作用 |
|---|---|
| R3 + 方向鍵右 | 打開或關閉選單 |
| R3 + 方向鍵左 | 快速輪盤：按住方向鍵左，用右搖桿指向項目，再放開方向鍵左（L1 / R1 切換五頁，圓圈鍵取消） |
| 方向鍵上 / 下 | 移動 |
| 方向鍵左 / 右 | 更改數值 |
| X 鍵 | 選擇 |
| 圓圈鍵 | 返回 |
| 三角鍵 | 把項目加到快速選單、熱鍵、快速輪盤或該頁最上面，也可以拿掉。在「生成存好的車」和「穿上存好的服裝」上，會加入目前選的欄位 |
| L1 / R1 | 切換主選單的上一項或下一項（要先到「設定 → 版面 → 選單樣式」選「分類」） |
| R3 | 搜尋：輸入中文或英文，找出這一頁和下層頁面的項目。也可以輸入車廠名稱，例如 `Karin` |

搖桿和其他按鍵還是由遊戲使用，所以選單開著時也能走路和開車。

## 修改翻譯

1. 修改 `menu/lang/zh_tw.json`（繁體）或 `menu/lang/zh_cn.json`（簡體）。左邊是英文原文，不要改；右邊是譯文。
   - `#` 代表數字，`{}` 代表會變動的文字，譯文裡都要保留。
   - 一句最多 199 bytes，大約 66 個中文字。
2. 執行 `python3 menu/lang/make_tables.py`，檢查譯文並產生 C++ 對照表。
3. 執行 `make test`，再執行 `make release`。

要列出選單裡還沒翻譯的文字，先執行 `make test`，再執行 `LIST_ENGLISH=1 build/tests/menu`。

選單在顯示文字時才查對照表，各頁面的英文原文沒有改動。原版新增的功能如果還沒有譯文，會先顯示英文。

## 編譯

需要 LLVM 的 `clang`、`ld.lld`、`llvm-objcopy` 和 `llvm-nm`，以及 Python 3.9 以上。製作 payload 還需要 [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk)，放在 `/opt/ps5-payload-sdk`，或用 `PS5_PAYLOAD_SDK` 指定位置。

```sh
make                              # 產生 build/openleonida.elf，含除錯資訊
make release                      # 產生可以給別人用的版本，放在 build/release/
make deploy PS5_HOST=<PS5 位址>    # 編譯並送到主機的 port 9021
make test                         # 在電腦上執行測試
make check                        # 提交前要通過的所有檢查
make help                         # 其他指令
```

macOS 要先把 Homebrew 的 LLVM 加到路徑：`export PATH="$PATH:/opt/homebrew/opt/llvm/bin"`。`make check` 還需要 `clang-format`、`clang-tidy` 和 `ruff`。

## 合併原版更新

```sh
git remote add upstream https://github.com/jamesst20/OpenLeonidaMenu.git   # 只需要做一次
git fetch upstream --tags
git merge -s ours --no-commit v新版-menu
git diff --binary v舊版-menu v新版-menu | git apply -3 --index
make test
git commit
```

把 `v舊版`、`v新版` 換成版本號，例如 `v0.7.0`。原作者會重寫 `leonida-menu` 分支的歷史，直接合併會有很多假衝突，所以只套用兩個正式版之間的差異。

`README.md` 可能會衝突，保留中文版即可；原版的內容放在 `README.en.md`。`menu/VERSION` 也會衝突，改成新版本號加 `-zh1`。

## 專案結構

| 資料夾 | 內容 |
|---|---|
| `base/` | 載入、繪圖、操作、API、位址和測試；中文版在這裡加了翻譯引擎 |
| `menu/` | 選單本身：頁面、功能、清單、圖片和測試 |
| `menu/lang/` | 中文譯文和產生對照表的工具 |

## 更多文件

- [THEMES.zh-TW.md](base/docs/THEMES.zh-TW.md)：自己做主題的顏色和圖片，不用寫程式（中文）

以下是給開發者的英文文件：

- [FORKING.md](base/docs/FORKING.md)：製作並更新自己的選單，附範例
- [API.md](base/docs/API.md)：頁面和功能可以使用的 API
- [OFFSETS.md](base/docs/OFFSETS.md)：遊戲位址，以及如何支援其他遊戲版本
- [LOADER.md](base/docs/LOADER.md)：選單怎麼載入到遊戲裡
- [RENDERING.md](base/docs/RENDERING.md)：選單怎麼畫出來
- [HTTP_API.md](base/docs/HTTP_API.md)：從 App、網頁或程式操作選單
- [EXTERNAL_INPUT.md](base/docs/EXTERNAL_INPUT.md)：用程式代替手把操作遊戲
- [NATIVES.md](base/docs/NATIVES.md) 和 [HOOKS.md](base/docs/HOOKS.md)：遊戲內部資料
