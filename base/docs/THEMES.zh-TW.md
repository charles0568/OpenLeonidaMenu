# 自己做主題

[English](THEMES.md)

你可以換掉選單的顏色、形狀和頂部圖片，不用寫程式。一個主題就是一個資料夾，裡面最多兩個檔案，複製到主機就能用。

```
/data/openleonida/themes/
  Sunset beach/
    theme.toml     顏色和其他外觀設定
    header.png     頂部圖片
```

資料夾名稱就是選單裡的主題名稱。兩個檔案都可以省略；沒有圖片時，會用預設主題的圖片。

> v0.8.0 起格式跟以前不同。v0.7.0 以前做的主題要照這份說明重寫。

## 製作步驟

1. 用 FTP 連到主機。
2. 打開 `/data/openleonida/themes/`。選單啟動時會建立這個資料夾。
3. 在裡面建立一個資料夾，例如 `Sunset beach`，把檔案放進去。
4. 把選單重新送到主機。它只在啟動時尋找主題，但遊戲不用關。
5. 到選單的「設定 → 主題」。你的主題排在內建主題後面，按方向鍵左可以更快找到。

## theme.toml

這是文字檔。最快的做法是只換顏色：

```toml
# Sunset beach，我的第一個主題

[colors]
dark = "#1C0C12"                # 項目後面的背景
bar = "#4A1030"                 # 標題列和按鍵提示的背景
light = "#FFF0E0"               # 文字
soft = "#FFD080"                # 數值和箭頭
accent = "#FF7A3C"              # 開關、滑桿和訊息
highlight = "#FFE3C8"           # 目前選取的項目
highlight_text = "#2A0F18"      # 選取項目的文字
```

其他部分會跟預設主題一樣，但換成你的顏色。想改更多，就加上要改的區段：

```toml
[colors]
dark = "#1C0C12"
accent = "#FF7A3C"

[fonts]
titles = "headline"

[menu]
background = ["#4A1030", "dark"]    # 漸層
gradient = "down"
corner_radius = 24

[menu.border]
show = true
color = "accent"

[switch]
corner_radius = 0               # 方形

[row.selected]                  # 目前選取的項目
corner_radius = 40              # 藥丸形狀
```

**可以改的項目全部列在預設主題 [Dusk Compact 的 theme.toml](../../menu/themes/Dusk%20Compact/theme.toml)**，每一行都有英文註解，從那裡複製就好。其他內建主題也在 [`menu/themes/`](../../menu/themes)。

### 寫法

- 一個 `[區段]` 就是選單上看得到的一樣東西，下面幾行寫它的外觀。
- `[名稱.selected]` 是同一樣東西在「目前選取的項目」上的外觀，例如 `[slider.selected]`。
- **顏色**是 `#` 加六個字元，跟網頁一樣；也可以寫 `[colors]` 裡的名稱，或自己加新名稱。在網路上搜尋「選色器」就能找到想要的顏色。
- **背景**可以寫兩個顏色，變成漸層。`gradient` 寫 `"right"` 是左到右，寫 `"down"` 是上到下。`opacity` 是不透明度，0 是完全透明，100 是完全不透明。
- **字型**可以用 `condensed`、`sans`、`regular`、`book`、`machine`、`headline`、`handwriting`，或 `[fonts]` 裡的名稱。`bold = true` 只對 `sans` 和 `regular` 有效。`condensed`、`headline`、`handwriting` 沒有中文字，遇到中文時會改用遊戲的中文字型。
- `show = false` 會隱藏邊框或線條。
- 顏色和文字要加引號；數字、`true` 和 `false` 不用。
- 引號外的 `#` 後面是給自己看的註解。
- 格式是 [TOML](https://toml.io)，許多編輯器會標出錯誤。每個值都要寫在同一行。

### 區段對照

| 區段 | 內容 |
|---|---|
| `[colors]`、`[fonts]` | 給其他區段使用的名稱 |
| `[menu]`、`[menu.border]`、`[menu.lines]` | 背景、圓角、邊框和裡面的線條 |
| `[header]`、`[title]` | 頂部圖片，和顯示頁面名稱的標題列 |
| `[row]`、`[row.selected]`、`[row.selected.edge]` | 項目的高度、文字和顏色，以及目前選取的項目 |
| `[heading]`、`[heading.lines]` | 各組項目之間的小標題 |
| `[feedback]` | 按下後出現的圓圈、打勾和閃光 |
| `[switch]`、`[switch.on]`、`[switch.off]` | 開關 |
| `[slider]`、`[scrollbar]` | 滑桿，和長頁面旁的捲軸 |
| `[button_hints]`、`[explanation]` | 按鍵提示，和解釋項目的說明框 |
| `[message]`、`[message.problem]` | 選單顯示的訊息 |
| `[card]`、`[card.title]`、`[card.bars]` | 選單旁的圖片、名稱，和下面的能力條，例如車速 |
| `[color_picker]` | 選顏色的面板 |
| `[wheel]`、`[wheel.selected]`、`[wheel.middle]`、`[wheel.title]` | 快速輪盤 |

你在「設定 → 顏色和字型」和「設定 → 版面」裡改過的項目，優先於主題。想看到主題完整的樣子，請用那裡的「重設顏色和字型」和「重設版面」。

## 圖片

`header.png` 最適合的大小要看 `[header]` 裡的 `height`：95 用 806 × 109 像素，190 用 806 × 218 像素。請把高度寫進主題，沒寫就用預設主題的高度。

- 其他大小也可以。圖片會縮放到填滿位置，太寬或太高的部分會從兩側平均裁掉，所以重要內容請放在中間。
- 選單樣式選「分類」時，只看得到寬度的一半多一點。`[header]` 的 `align` 決定留下哪一邊：`"left"`、`"center"` 或 `"right"`。
- 請存成一般的 PNG：每色 8 位元的 RGB 或 RGBA，或 256 色，不要交錯。JPG 不能用，改副檔名也不行。
- 圖片透明的地方會顯示主題的背景顏色。
- 上限是總共 400 萬像素、單邊 4096 像素、檔案 8 MB。

請只用你有權使用的圖片，要把主題分享給別人時更要注意。

## 沒有作用時

查看 `/data/openleonida/loader.log`。開頭有 `themes:` 的行會寫出找到了什麼、哪裡有錯，例如：

```
themes: Sunset beach/theme.toml, line 4: "red" is not a colour like "#E8705A" or a name from [colors]
themes: Sunset beach/header.png is not used: save it without interlacing
```

第一行表示第 4 行的 `red` 不是正確的顏色寫法；第二行表示圖片沒有使用，要改存成不交錯的格式。

| 看到的情況 | 原因 |
|---|---|
| 清單裡沒有你的主題 | 複製主題後要重新送出選單。資料夾要直接放在 `themes` 裡，不能再包一層。只會使用按字母排序的前 16 個，名稱最多 63 個字母。 |
| `Sunset beach (missing)` | 你選了這個主題，但資料夾不見了或改了名字。選單會先用預設主題的外觀，直到資料夾回來，或你選了別的主題。 |
| 顯示選單原本的圖片，不是你的 | 紀錄檔會寫出圖片哪裡有問題。 |
| 新圖片沒有出現 | 先選別的主題再選回來，或重新送出選單。 |

壞掉的檔案不會傷到遊戲，選單會略過不能用的內容。
