# ZBrush 哥德雕刻準備（Nightmare）

尖拱框 / 玫瑰窗 / 荊棘藤 / 血滴 / HUD 角飾浮雕：ZScript 批次生成浮雕底座 → 手工雕刻細節 →
烘法線圖 + 高度圖 + 匯出 OBJ → UE 匯入 `/Game/UI/Gothic`。

> **狀態：互動版離線準備完成、尚未雕刻實跑；batch 版 2026-12-22
> 探針實跑卡在 ZBrush 啟動 scratch 寫入權限（見文末 Batch 模式）。**
> 第一次執行是驗證執行，
> 請照下面檢查點 A–D 逐項確認；任何一項不符就停下來記錄，不要硬雕下去。

設計是原創程序化哥德裝飾（尖拱、玫瑰窗、荊棘、血滴），只取氛圍，
不複製任何遊戲的素材、圖示或造型。取代目前程序手繪版哥德圖樣之前，
先以本流程產出的浮雕貼圖在 HUD / 首頁上實測曝光與可讀性。

## 邊界（先講清楚）

- ZBrush 安裝在 `D:\DDD\ZBrush 2022`：**只由你本人啟動使用**。
  本腳本不寫入、不複製任何檔案到安裝資料夾（不放 `ZStartup` / `ZPlugs64`），
  不碰授權檢查、不繞過啟用流程。
- 腳本從 agent 資料夾載入：
  `D:\DDD\agent\nightmare\Tools\ZBrush\GothicOrnament.txt`
  ZBrush 會在同資料夾產生編譯檔 `GothicOrnament.zsc`（agent 資料夾內，可刪）。
- 所有輸出只寫到 agent 資料夾：
  `D:\DDD\agent\nightmare\ThirdParty\ZBrushGothic\Exports\`
- 之後若要助理遠端接手，只讀你當次指定的資料夾（預設就是上面兩個），
  每次先確認；不瀏覽安裝資料夾、不碰專案外個人檔案。

## 檔案

| 檔案 | 用途 |
|---|---|
| `Tools/ZBrush/GothicOrnament.txt` | ZScript：00–09 號按鈕（建底座 / 合併 / 烘焙準備 / 匯出） |
| `Tools/ZBrush/check_zscript.py` | 離線靜態檢查（括號、VarDef 位置、routine 對應、介面路徑清單） |
| `Scripts/import_gothic_ornament.py` | UE 匯入：貼圖進 `/Game/UI/Gothic`（法線/高度設定、缺檔報告） |
| `ThirdParty/ZBrushGothic/Exports/` | ZBrush 輸出（OBJ + PNG），UE 腳本從這裡讀 |

## 準備（只做一次）

1. 確認輸出資料夾存在（PowerShell，路徑在 agent 資料夾內）：
   `New-Item -ItemType Directory -Force D:\DDD\agent\nightmare\ThirdParty\ZBrushGothic\Exports`
2. 啟動 ZBrush（你平常的方式），關掉 LightBox。
3. 載入腳本：`ZScript` 面板 → `Load` → 選
   `D:\DDD\agent\nightmare\Tools\ZBrush\GothicOrnament.txt`。
   按鈕出現在 `ZPlugin > Nightmare Gothic`。
4. 按 `00 Check Setup`：確認版本與輸出路徑顯示正確。

## 每個母題的流程（五個母題各跑一輪）

### 1. 建底座（按鈕 01–04）

1. 新文件（`Ctrl+N`）→ Tool 面板選 `Cube3D` → 在畫布拖出方塊 →
   按 `T` 進 Edit → `Tool > Make PolyMesh3D`。
   此時工具應只有 1 個 subtool（種子方塊會變成背板）。
2. 按對應母題按鈕（01 尖拱 / 02 玫瑰窗 / 03 荊棘藤 / 04 血滴 / 09 HUD 角飾）。
   腳本會批次 Append 基本體並定位（背板 + 零件 subtools）。
3. **檢查點 A（第一次必看）**：
   - Append 彈出選單若停住沒選到：手動點該基本體，並記下彈出名稱
     （腳本用 `PopUp:Cube3D` 等名稱選取；名稱不同就改 `GothicOrnament.txt`
     裡的 `AppendPlace` 第一參數）。
   - 尖拱頂 / 血滴尖端朝上、玫瑰窗圓環正對觀者、零件朝 +Z 凸出。
     若上下顛倒或圓環側向，記錄下來先別雕——代表軸向假設要改。
   - 零件大小比例大致如預期（Geometry 尺寸滑桿為絕對值）。
4. 存檔：`Ctrl+S` 存 ZPR 到 `Exports\Work\<母題>_base.zpr`（資料夾自建）。

### 2. 合併 + 雕刻（按鈕 05）

1. 按 `05 Merge and DynaMesh`：可見 subtools 合併成新工具 →
   DynaMesh 熔接（Resolution 256）→ 細分 2 級。
   中途會停下來讓你確認「合併後工具已啟用」，不對就 Cancel。
2. 手工雕刻細節（這是 ZBrush 的價值所在，腳本不錄筆刷——
   `CanvasStroke` 錄製重播不可靠，刻意不用）：
   - 對稱：尖拱 / 玫瑰窗 / 血滴開 X 對稱（`Transform > Activate Symmetry`，X）；
     荊棘藤與 HUD 角飾不開（角飾在 UE 以 UV 鏡像重用四角）。
   - 筆刷：`ClayBuildup` 堆量、`DamStandard` 刻線、`TrimDynamic` 切面、
     `hPolish` 磨邊、`Smooth`（Shift）收尾；石材感用 `Noise` 或 alpha 疊。
   - 背板背面保持平整，不要雕穿背板；浮雕高度控制在背板前方。
   - 邊緣倒角要夠，法線圖才讀得出輪廓。
3. 存檔 `<母題>_sculpt.zpr`。**檢查點 B**：正面看輪廓成立、
   沒有破洞 / 自交、背板完整。

### 3. 烘焙準備（按鈕 06）

按 `06 Bake Prep LowPoly UV`（啟用中的必須是雕好的高模、且只有 1 個 subtool）：
複製 → ZRemesher 低模（目標約 6k 面）→ UV Master 展開 →
細分 3 級 → ProjectAll 投影回細節 → 回 SDiv 1。
每段破壞性步驟前都會停下來確認（尤其「啟用中的是複製品不是高模」）。

**檢查點 C**：低模外形接近浮雕、UV 無重疊
（`Tool > UV Map > Morph UV` 看展開圖）、投影後細節回來了。
ZRemesher / UV Master 路徑若在你的 2022 版不同，腳本會跳過該步
（GuardPress），改手動執行同名功能再繼續。

### 4. 匯出（按鈕 07 / 08）

1. 隱藏高模備份（眼睛圖示關掉），低模保持啟用。
2. `Motif Index` 滑桿選母題：1 尖拱 / 2 玫瑰窗 / 3 荊棘藤 / 4 血滴。
3. 按 `07 Export OBJ Normal Height`，輸出到 Exports：
   - `<母題>_Low.obj`（SDiv 1 低模）
   - `T_Gothic_<母題>_Normal.png`（2048、切線空間、已 FlipG 配合 UE DirectX、已 Flip V）
   - `T_Gothic_<母題>_Height.png`（2048 灰階高度，來自 displacement 烘焙、已 Flip V）
4. 需要高模時：選高模備份、SDiv 拉高，按 `08 Export High OBJ`。
5. **檢查點 D**：三個檔案存在且非空；打開 PNG 看：
   法線圖以藍紫為底、浮雕凸起方向正確（光從左上來時左上亮）；
   高度圖凸起處較亮、背板為中灰附近。
   若匯出時跳出存檔對話框（PNG 不支援該路徑），改存 TIF、同主檔名，
   UE 腳本認 `.png/.tif/.tga/.jpg`。

預期輸出（五母題齊全時）：

```
ThirdParty/ZBrushGothic/Exports/
  PointedArch_Low.obj   T_Gothic_PointedArch_Normal.png   T_Gothic_PointedArch_Height.png
  RoseWindow_Low.obj    T_Gothic_RoseWindow_Normal.png    T_Gothic_RoseWindow_Height.png
  ThornVine_Low.obj     T_Gothic_ThornVine_Normal.png     T_Gothic_ThornVine_Height.png
  BloodDrop_Low.obj     T_Gothic_BloodDrop_Normal.png     T_Gothic_BloodDrop_Height.png
  HudCorner_Low.obj     T_Gothic_HudCorner_Normal.png     T_Gothic_HudCorner_Height.png
  （選配）<母題>_High.obj、Work/*.zpr
```

## UE 匯入

在編輯器 Python 或 headless 執行（UE 路徑依本機 `ue.local.env`）：

```
UnrealEditor-Cmd.exe D:\DDD\agent\nightmare\Nightmare.uproject -run=pythonscript -script="D:/DDD/agent/nightmare/Scripts/import_gothic_ornament.py" -unattended -nosplash -nop4
# (uproject/script 都要用絕對路徑；2026-12-22 實跑 exit 0，缺檔誠實列 missing)
```

- 貼圖進 `/Game/UI/Gothic`，命名 `T_Gothic_<母題>_Normal/Height`。
- 法線圖：`TC_NORMALMAP`、sRGB 關、`flip_green_channel` 關
  （ZBrush 端已 FlipG，不要重複翻）。
- 高度圖：sRGB 關、灰階壓縮（若該 UE 版有 `TC_GRAYSCALE`）。
- 兩者 LOD group 設 UI。缺哪個母題會在 log 以 `GOTHIC_IMPORT missing` 列出，
  不會假裝成功。
- OBJ 預設不匯入；要進 `/Game/UI/Gothic/Meshes` 把腳本 `IMPORT_MESHES` 改 `True`。
- 之後接 HUD / 首頁材質是下一步（不在本腳本範圍）：以高度圖做遮罩/浮雕感、
  法線圖打光，取代或疊加現有程序手繪圖樣，PIE 驗證曝光後再定案。

## 疑難排解

| 症狀 | 處理 |
|---|---|
| 按鈕沒出現 | 腳本沒載入成功：看 ZScript 面板錯誤訊息；確認載入的是 agent 資料夾的 `.txt` |
| Append 彈出選單停住 | 手動點基本體；記下正確彈出名稱，改 `AppendPlace` 參數 |
| 零件位置/大小全錯 | Geometry 滑桿語意不同：先只跑尖拱、截圖記錄，再調整 `PlaceActive` |
| 旋轉方向相反 | Deformation Rotate 符號相反：把該零件角度取負 |
| 合併後啟用的不是新工具 | 在 05 的確認框按 Cancel，手動選 `Merged_...` 工具再重跑後段 |
| ZRemesher / UV Master 沒動作 | 路徑不同被 Guard 跳過：手動執行 `Tool > Geometry > ZRemesher`、`ZPlugin > UV Master > Unwrap` |
| 法線圖凹凸相反 | UE 端把 `flip_green_channel` 打開重匯，或 ZBrush 端關 FlipG 重烘（二選一，勿兩邊都翻） |
| 貼圖上下顛倒 | Flip V 只應做一次：確認匯出後沒再手動翻；UE 端可用材質 UV 翻轉驗證 |
| 高度圖全灰 | SDiv 不在 1 或沒有細分層級：回 06 重做，烘焙必須在 SDiv 1 且有高層級細節 |

介面路徑核對法：滑鼠停在 ZBrush 按鈕上按住 `Ctrl`，提示底部會顯示
button path；與 `check_zscript.py` 列出的清單逐項對照即可。

## 校稿紀錄（離線，未實跑）

- 第一遍（結構）：`check_zscript.py` 檢查括號平衡、VarDef 只在頂層、
  RoutineCall 都有定義；ZScript 語法對照 Maxon 官方 Command Reference
  （IButton/ISlider/RoutineDef/Loop/If/MessageOKCancel 簽名）。
  官方參考查無 `CreateDirectory`，故改為 README 先建資料夾，腳本不建目錄。
- 第二遍（語意）：介面路徑對照官方文件與公開範例
  （SubTool Append/Duplicate/MergeVisible、Geometry Divide/DynaMesh/Resolution、
  Deformation Rotate、Normal Map Create/Clone、Displacement Create/Clone、
  UV Master Unwrap、Tool Export + FileNameSetNext）。
  開關類按鈕一律先 `IGet` 再決定按/放，避免 IPress 切換把已開的關掉；
  破壞性步驟（合併、ZRemesher）前有確認框；種子工具檢查（Edit 開、1 個 subtool）。
- 未驗證：Append 彈出名稱、基本體預設軸向、Geometry 滑桿絕對值語意、
  PNG 匯出支援、ZRemesher 目標面數滑桿路徑——全部列在檢查點 A–D，
  第一次實跑時逐項確認並回填本檔。

## Batch 模式（2026-12-22 實跑探針：卡在啟動，未驗證雕刻）

全自動版：`GothicBatchTemplate.txt`（一母題一啟動、無對話框、stage log、
烘焙匯出後寫 `batch_done_<母題>.txt` 並自動關閉）+
`Scripts/run_zbrush_gothic.ps1 -Motif <PointedArch|RoseWindow|ThornVine|BloodDrop|HudCorner|All>`
（產生 `GothicBatchRun.txt`、以腳本為參數啟動 ZBrush、等 done marker、
逾時只殺自己 spawn 的 process；已知啟動 file-error 對話框會自動按掉，
授權/未知對話框不碰、直接逾時失敗）。探針版 `GothicBatchProbe.txt`
只寫 `batch_probe.txt` 後關閉，用來先驗證啟動。

2026-12-22 以 `nightmare-agent`（SSH session 0）實跑探針三輪結果：
ZBrush 啟動即跳 `Unable To Save File`：
`D:\DDD\ZBrush 2022/VMEM//ZBrushData2022/ZBrushScratchDiskPath`
（`VMEM` 資料夾不存在；安裝資料夾對 agent 帳號唯讀是刻意的邊界）。
按掉 4 個 file-error 後跳 `FILE ERROR` Yes/No，選 Yes 繼續後
ZBrush 直接 crash（exit `0xC0000409`），腳本從未執行、無 marker、
無 `.zsc` 編譯檔。這不是授權對話框，是 scratch/config 寫入權限。

解鎖步驟（需你本人做，助理不改安裝資料夾權限）：

1. 建立資料夾 `D:\DDD\ZBrush 2022\VMEM\ZBrushData2022`。
2. 只對該資料夾給 `nightmare-agent` Modify（比照 agent 專用目錄的
   最小權限；不要給整個 ZBrush 安裝資料夾）。
3. 通知助理重跑探針：
   `powershell -File Scripts\run_zbrush_gothic.ps1 -TimeoutSeconds 90`
   看到 `ZBRUSH_BATCH OK` + `batch_probe.txt` 才算啟動通。
4. 之後跑 `-Motif All -TimeoutSeconds 900`；每母題看
   `batch_stage_<母題>.txt` 停在哪一段、Exports 是否齊
   `_Low.obj` / `_Normal.png` / `_Height.png` / `_High.ztl`。
   Batch 種子假設（啟動工具 1 個 subtool、Append/Delete 不需 Edit）
   與 Append 彈出名稱、軸向等仍是第一次實跑檢查點，未驗證前
   不要宣稱雕刻完成；手工雕刻細節仍走上面互動流程（按鈕 01–09）。

替代路線（不改權限）：你本人互動啟動 ZBrush，載入
`Tools/ZBrush/GothicOrnament.txt` 照檢查點 A–D 雕刻匯出，或載入
batch 產生的 `GothicBatchRun.txt`（先由 runner 產生或手動把
`__MOTIF_NAME__/__MOTIF_INDEX__` 換掉）。

## Relief sprite 導入（UE 端已接好，待 bake）

```
python Scripts/make_gothic_relief_sprites.py   # Height+Normal -> Relief RGBA
UnrealEditor-Cmd.exe D:\DDD\agent\nightmare\Nightmare.uproject -run=pythonscript -script="D:/DDD/agent/nightmare/Scripts/import_gothic_ornament.py" -unattended -nosplash -nop4
# (uproject/script 都要用絕對路徑；2026-12-22 實跑 exit 0，缺檔誠實列 missing)
```

- `make_gothic_relief_sprites.py`：高度圖背板電平切 alpha、法線圖打光、
  黃銅/血色 tint，產 `T_Gothic_<母題>_Relief.png` 與鏡像四角的
  `T_Gothic_HudCornerFrame_Relief.png`（Slate brush 不能鏡像）。
  已用合成 bake 離線驗證切圖與打光；真 bake 的背板電平/邊緣待實測。
- `import_gothic_ornament.py` 一併匯入 Relief（sRGB、UI LOD）到
  `/Game/UI/Gothic`；缺檔照舊以 `GOTHIC_IMPORT missing` 列出。
- `NightmareGothicOrnamentWidget`：Relief 貼圖存在就畫浮雕 sprite
  （首頁玫瑰窗/兩側尖拱/血滴、標題荊棘分隔、HUD 四角框），
  不存在自動退回程序手繪線稿，不會因缺 bake 破版。

## 2026-12-22 夜間實跑完成（agent batch）
VMEM\ZBrushData2022 給 nightmare-agent Modify 後，probe OK
（2022.050049，WinTab 對話框由 runner 自動按掉）。五母題 batch
全 OK：種子 Cube3D 畫布+Edit、Append 後須 SubToolSelect 新
subtool 才 PlaceActive、MergeVisible 後 ToolSelect 最後一個
（Merged_ 工具）、DynaMesh 96+Polish/Inflate、匯出 OBJ。
Height/Normal 由 Scripts/render_gothic_maps.py 從 ZBrush OBJ
正投影渲染（PUV/ZRemesher bake 在 batch 會卡且打散輪廓），
Relief sprite 後 UE import 16/16，首頁/HUD 抓圖兩遍確認
尖拱/玫瑰/角框浮雕上畫面。玫瑰窗改輻條+花苞（Ring3D 軸向
不合）、血滴錐體 180 度。未手工雕刻細節，PIE 手感待使用者。
