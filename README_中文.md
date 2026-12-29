# OpenLeonidaMenu 中文版

這是 [jamesst20/OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu) 的中文分支，非官方。
功能跟原版一樣，只加了中文介面。授權同原版（MIT，見 `LICENSE`）。

- 對應原版：v0.6.2 完整選單（`leonida-menu` 分支）
- 支援：`PPSA01547`、`PPSA38500`，遊戲版本 `01.002.001`、`01.003.001`
- 只用在自己的主機和遊戲，只玩單人故事模式。使用前先備份故事存檔。

## 使用方法

1. PS5 要先破解，並開著 payload 載入器（port 9021）。不用先跑 ps5debug。
2. 把遊戲語言設成中文。遊戲只會載入目前語言的字型，設成英文時中文會變方塊。
3. 把 `.elf` 送到 PS5 的 port 9021。
4. 進故事模式，按 R3 + 方向鍵右打開選單。

## 換語言

主選單倒數第二項「設定」→ 第一列「Language / 語言」，可以選繁體中文、简体中文、English。
繁體字和簡體字的字型不同，請選跟遊戲一樣的那一種。

用 R3 搜尋時，打中文或英文都找得到。

## 哪些還是英文

車名、槍名、人名、店名和地名保留英文。車子外觀、零件和服裝清單裡的名字也大多是英文。

## 改翻譯

1. 改 `menu/lang/zh_tw.json`（繁體）或 `menu/lang/zh_cn.json`（簡體）。左邊是英文原文，不要動；右邊是譯文。
   - `#` 代表數字，`{}` 代表會變的文字，譯文要照樣留著。
   - 一句最多 199 bytes，大約 66 個中文字。
2. 執行 `python3 menu/lang/make_tables.py`，它會檢查並產生 C++ 對照表。
3. 執行 `make test`，再執行 `make release`。

列出還沒翻的句子：`LIST_ENGLISH=1 build/tests/menu`

## 跟上原版更新

```sh
git fetch upstream
git merge upstream/leonida-menu
make test
```

翻譯是在顯示文字的那一刻才查表，沒有改動原版各頁面的英文，所以合併時很少衝突。
新功能沒有譯文時會顯示英文。
