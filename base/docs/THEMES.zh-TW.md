# 自己做主題

[English](THEMES.md)

你可以換掉選單的顏色、頂部圖片和底部圖片，不用寫程式。一個主題就是一個資料夾，裡面最多三個檔案，複製到主機就能用。

```
/data/openleonida/themes/
  Sunset/
    theme.toml     顏色和其他外觀設定
    header.png     頂部圖片
    footer.png     底部圖片
```

資料夾名稱就是選單裡的主題名稱。三個檔案都可以省略；沒有圖片時，會用選單原本的圖片。

## 製作步驟

1. 用 FTP 連到主機。
2. 打開 `/data/openleonida/themes/`。選單啟動時會建立這個資料夾。
3. 在裡面建立一個資料夾，例如 `Sunset`，把檔案放進去。
4. 把選單重新送到主機。它只在啟動時尋找主題，但遊戲不用關。
5. 到選單的「設定 → 主題」。你的主題排在內建主題後面，按方向鍵左可以更快找到。

## theme.toml

這是文字檔，一行一項設定。複製下面的範例，再改成你要的樣子：

```toml
# Sunset，我的第一個主題

# 兩個主要顏色。列和控制項會從左邊的顏色漸變到右邊的顏色
left = "#FF7A3C"
right = "#4A1030"

# 列的背景，以及所有文字
background = "#14080C"
text = "#FFF0E0"

# 只改某個部位的顏色
selected_row_left = "#FFB040"
values = "#FFD080"
icons = "#FFB040"

# 不透明度：100 是完全看不到後面的遊戲
bar_opacity = 50
background_opacity = 60

# 0 是直角，40 是很圓的角
corner_radius = 0

title_font = "headline"
option_font = "condensed"
```

- 格式是 [TOML](https://toml.io)，許多編輯器會標出錯誤。主題只會用到上面這幾種寫法。
- 顏色和字型要加引號，數字不用。
- 顏色的寫法跟網頁一樣：`#` 加六個字元。在網路上搜尋「選色器」就能找到想要的顏色。
- 每一行都可以省略。省略的部位會跟選單的第一個主題一樣。
- 引號外的 `#` 後面是給自己看的註解。

| 名稱 | 值 |
|---|---|
| `left`、`right` | 兩個主要顏色 |
| `text` | 所有文字的顏色 |
| `title_bar_left`、`title_bar_right` | 顯示頁面名稱的標題列 |
| `selected_row_left`、`selected_row_right` | 目前選取的列 |
| `controls_left`、`controls_right` | 開關、滑桿和捲軸 |
| `background` | 列的背景 |
| `titles`、`headings`、`options`、`values` | 標題、小標題、選項和數值的文字顏色 |
| `icons` | 沒有指定顏色的圖示 |
| `bar_opacity`、`background_opacity` | 0 到 100 |
| `corner_radius` | 0 到 40 |
| `title_font`、`option_font` | `condensed`、`regular`、`bold`、`sans`、`sans_bold`、`book`、`machine`、`headline` 或 `handwriting` |

你在「設定 → 顏色和字型」和「設定 → 版面」裡改過的項目，優先於主題。想看到主題完整的樣子，請用「重設顏色和字型」，並在「圓角」上按方塊鍵還原。

## 圖片

| 檔案 | 最適合的大小 |
|---|---|
| `header.png` | 806 × 218 像素 |
| `footer.png` | 806 × 76 像素 |

- 其他大小也可以。圖片會縮放到填滿位置，太寬或太高的部分會從兩側平均裁掉，所以重要內容請放在中間。
- 請存成一般的 PNG：每色 8 位元的 RGB 或 RGBA，或 256 色，不要交錯。JPG 不能用，改副檔名也不行。
- 圖片透明的地方會顯示主題的背景顏色。
- 上限是總共 400 萬像素、單邊 4096 像素、檔案 8 MB。

請只用你有權使用的圖片，要把主題分享給別人時更要注意。

## 沒有作用時

查看 `/data/openleonida/loader.log`。開頭有 `themes:` 的行會寫出找到了什麼、哪裡有錯，例如：

```
themes: Sunset/theme.toml, line 4: "red" is not a colour like #E8705A
themes: Sunset/header.png is not used: save it without interlacing
```

第一行表示第 4 行的 `red` 不是正確的顏色寫法；第二行表示圖片沒有使用，要改存成不交錯的格式。

| 看到的情況 | 原因 |
|---|---|
| 清單裡沒有你的主題 | 複製主題後要重新送出選單。資料夾要直接放在 `themes` 裡，不能再包一層。只會使用按字母排序的前 16 個，名稱最多 63 個字母。 |
| `Sunset（找不到）` | 你選了這個主題，但資料夾不見了或改了名字。選單會先用第一個主題的外觀，直到資料夾回來，或你選了別的主題。 |
| 顯示選單原本的圖片，不是你的 | 紀錄檔會寫出圖片哪裡有問題。 |
| 新圖片沒有出現 | 先選別的主題再選回來，或重新送出選單。 |

壞掉的檔案不會傷到遊戲，選單會略過不能用的內容。
