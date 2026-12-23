# Nightmare — Editor 開發組裝追蹤（步驟 1–11）

> 更新日期：2026-09-10  
> 目的：把「規則層已完成」之後、在 **Unreal Editor** 要做的人工組裝收成一頁，方便勾選追蹤。  
> 狀態：`[x]` 已完成　`[ ]` 待執行　`[~]` 可選／替代路徑　`[—]` 僅說明、無需勾選  
> 相關：規則進度見 `docs/GAMEPLAY_SLICE.md`；灰盒／玩法延伸待辦見同文件 **§7**；基建閉環見 `docs/SETUP_PHASES.md`；交接見 `docs/SESSION_HANDOFF.md`。

---

## 總覽進度

| # | 步驟 | 狀態 | 備註 |
|---|------|------|------|
| 1 | 搞懂名詞 | `[~]` | Outliner／Details／Content Browser 已用過 |
| 2 | 打開 Editor | `[x]` | |
| 3 | 關卡 | `[x]` | `Content/Map/L_Dev.umap` |
| 4 | 地板／燈／Player Start | `[x]` | 權威地面 **`GS_LotPad`**；店內 `StoreCeilLight_*`；PlayerStart 棚前；勿對齊 Landscape 串流 Z |
| 5 | 建 `BP_DevPawn` 並掛 Component | `[~]` | Character 版 BP 曾重建；**現行玩法改走 C++ `NightmareDevCharacter`**（BP 可留作參考） |
| 6 | 讓玩家控制該 Pawn | `[x]` | `NightmareDevGameMode` 預設 Pawn；關卡已無搶控制的 `BP_DevPawn_Dev` |
| 7 | 放置 `NightmarePickupActor` | `[x]` | 關卡已放 `GrayPickup_A/B/C`（旋轉灰盒） |
| 8 | PIE 煙霧驗證 | `[x]` | 可 WASD／滑鼠；第三人稱臂相機；左上 **U9 圖示功能列**（舊螢幕字 HUD 改測試模式） |
| 9 | Tick／撿物橋接 | `[x]` 路徑 B | Tick + E／F／1–3；**P11** Space 跳躍 |
| 10 | 敵人 PIE（P4–P7） | `[ ]` | 開局邊緣刷怪 → 追趕／碰觸扣體力＋後跳＋消失 |
| 11 | 功能列 HUD PIE（U9） | `[ ]` | 色塊血條／三格／狀態圖示；數字僅測試模式。清單見 `GAMEPLAY_SLICE` §7.3.1 |

**目前焦點：** **U9 功能列 PIE 驗收**（步驟 11）與敵人 PIE（步驟 10）。C++／Spec 皆已綠。

---

## 步驟 1 — 搞懂名詞 `[—]`

| 詞 | 白話 |
|----|------|
| **Unreal Editor** | 有視窗的 Unreal，用來開專案、擺關卡、按 ▶ 試玩（不是 Cursor） |
| **專案** | `Nightmare.uproject` 所在的遊戲資料夾 |
| **關卡／地圖（Level）** | 場景，存成 `.umap` |
| **Actor** | 能放進關卡的東西；`ANightmarePickupActor` 是 Actor |
| **Component** | 掛在 Actor 上的功能零件；體力／背包／勝負是 Component，**不能單獨丟在空地** |
| **Blueprint（BP）** | 編輯器裡組裝的子類，方便掛組件、調數值 |
| **PIE** | Play In Editor（編輯器內播放） |
| **Content Browser** | **資源資料夾面板**（通常在視窗下方）。看不到就：**Window → Content Browser**。這裡有 `Blueprints`、`Map` 等檔案；**拖進關卡**才會在 Outliner 出現實例 |
| **World Outliner** | 本關卡 Actor 清單 |
| **Details** | 選中物件的屬性面板 |

```text
關卡（Level）
  └── Actor（玩家、地上物品）
        └── Component（Stamina / Inventory / Match…）
```

---

## 步驟 2–4 — 關卡準備 `[x]`

`L_Dev`；加油站站區以 **`GS_LotPad` + `GS_*` + `StoreCeilLight_*`** 為準（詳 `GAMEPLAY_SLICE` §7.1）。Open World 地景可當遠景，**不可當站區權威高度**。

---

## 步驟 5–6 — Pawn／控制 `[x]`（路徑 B）

勿再依賴關卡內 Auto Possess 的舊 BP 搶控制。預設：`ANightmareDevGameMode` → `ANightmareDevCharacter`。

---

## 步驟 7 — Pickup `[x]`

關卡實例：`GrayPickup_A`／`B`／`C`（`ANightmarePickupActor` 旋轉灰盒）。走近 **E** 撿入三格背包。

---

## 步驟 8 — PIE 煙霧 `[x]`

| 已確認 | 備註 |
|--------|------|
| WASD／滑鼠 | Enhanced Input（程式建立 IMC） |
| 第三人稱灰盒角色 | GrayboxBody／Head |
| Dev HUD | **U9** 左上色塊功能列（體力／三格／狀態）；數字與操作提示僅測試模式 |

步驟 8 通過 =「組裝看得見」；不等于「一局可玩」。

---

## 步驟 9 — 可玩橋接（Tick／撿物） `[x]` 路徑 B

規則層 API 需被呼叫才會動（Spec 用注入時間；預設 `bCanEverTick=false`）。

### 路徑 A — 藍圖橋接（人工） `[ ]`（未採用）

在 `BP_DevPawn`：

1. `[ ]` Event Tick → 呼叫 Stamina 的 **Tick Stamina**（Delta Seconds）
2. `[ ]` Event Tick → 呼叫 Match 的 **Tick Match**（Delta Seconds + Stamina 組件）
3. `[ ]` 按鍵（例如 E）→ 對附近 Pickup 呼叫 **Try Collect Into**（傳入自己的 Inventory）
4. `[ ]` 按鍵呼叫 Inventory **Try Use Slot**（選中格 + Stamina）

### 路徑 B — C++ DevCharacter／DevGameMode（Loop Engineering） `[x]`

已落地：`ANightmareDevCharacter` + `ANightmareDevGameMode`；`DefaultEngine.ini` → `GlobalDefaultGameMode`。  
輸入：WASD／滑鼠、**E** 撿、**1／2／3** 選格、**F** 用選中格（一次一格）。  
HUD：**U9** 左上色塊列（體力 10＋4 預留、三格金框選中、五狀態色塊）。舊 `Stamina: 1000 / 1000`／`>n<`／WASD 字僅在 **Test Mode Hud**。

### 路徑 C — Editor MCP 協助組裝 `[~]`

| 選項 | 狀態 |
|------|------|
| Epic 官方 Unreal MCP（5.8 Experimental） | `[ ]` 未接上 Cursor |
| **chongdashu/unreal-mcp（專案級）** | `[x]` 已通；協助過 BP／刪錯誤實例；Character parent／輸入最終以 C++ 路徑 B 為準 |
| 其他社群（如 db-lyon/ue-mcp） | `[ ]` 未安裝 |

MCP 可協助步驟 3–7 的「點 Editor」；**不能取代** Spec／雙閘門。

**步驟 9 完成判準：** PIE 左上角可見 **U9 色塊**體力／三格／狀態（預設無常駐數字）；E 撿後對應格由空→持有；**1／2／3** 金框切格後 **F** 只耗用選中格；用盡後該格回空；超時／歸零 Match 色塊變金／紅。

---

## 步驟 10 — 敵人 PIE 驗收（P4–P7） `[ ]`

> 需用**本機已編譯**的 Editor binary（Live Coding 衝突時先關 Editor 再 `build_and_test`）。

### 開局預期

| 檢查 | 預期 |
|------|------|
| HUD `Enemies: alive=N` | **測試模式才有字**。預設看左上**敵人色塊**：有活敵時變亮。勾 `bTestModeHud` 後可見 `alive=N`；開局約 **3**（`InitialSpawnCount`）；之後每 12–20s 可能再刷（上限 4 隻）；開局另有 3 個物品 |
| 視野 | 站區邊緣有**高瘦灰立方**敵人；會 Chase／Wander |
| 操作提示 | 預設無底列字；測試模式才有 `Touch enemy=hit` |

### 碰觸預期（P6／P7）

1. 走近邊緣敵人（或等它追上來）  
2. **碰到** → 體力減少（色塊每格約 100，單次 5–20 可能不少格，以測試模式數字為準）；角色**後跳**（同 P3 knockback）。測試模式才有紅字 toast `Enemy hit! stamina -X`
3. 該敵人消失；測試模式 `alive` 減 1；預設僅敵人色塊可能變暗（若場上已無活敵）  

### 勾選

| # | 項目 | 狀態 |
|---|------|------|
| 10.1 | 開局看到邊緣灰盒敵人（測試模式可對 `alive≥1`） | `[ ]` |
| 10.2 | 敵人會移動（追／遊走） | `[ ]` |
| 10.3 | 碰觸扣體力＋toast＋後跳＋despawn | `[ ]` |

通過後把上表改 `[x]`，並在下方「勾選紀錄」記一筆。

---

## 步驟 11 — 功能列 HUD PIE（U9） `[ ]`

> C++／Spec 已過（`Nightmare.Hud`，2026-09-10）。需用**本機已編譯** Editor（Live Coding 衝突時先關 Editor 再 `build_and_test`）。完整契約見 `docs/GAMEPLAY_SLICE.md` **§7.3.1**。

### 預設（Test Mode Hud = 關）

進關後畫面左上應只有色塊，沒有常駐 `Stamina:`／`Inventory`／`WASD` 字。

### 勾選

| # | 項目 | 狀態 |
|---|------|------|
| 11.1 | 進關左上見色塊列，沒有 `Stamina: …` 常駐字 | `[ ]` |
| 11.2 | 體力頭尾可辨（左青綠、右深紅）；耗體力時亮格變少 | `[ ]` |
| 11.3 | 有效格右側有較暗預留格 | `[ ]` |
| 11.4 | 三格空欄可辨；`1`/`2`/`3` 選中金框 | `[ ]` |
| 11.5 | `E` 撿入：該格空→持有色 | `[ ]` |
| 11.6 | 選中格 `F` 用盡：該格回空 | `[ ]` |
| 11.7 | 加速／跳躍生效時對應色塊變亮，結束後變暗 | `[ ]` |
| 11.8 | Details → `Nightmare|HUD` → **Test Mode Hud** 才出現數字／WASD／`Enemies: alive=` | `[ ]` |

通過後把步驟 11 與上表改 `[x]`，並在「勾選紀錄」記一筆。

---

## 與 Loop Engineering 的分工

| 已完成（C++／Spec／閘門） | 本文件追蹤（Editor／橋接） |
|---------------------------|----------------------------|
| Stamina / Item / Inventory / Match / Spawn / Pickup 規則 | 步驟 2–9 組裝與煙霧 |
| `Nightmare.*` Automation 綠燈 | PIE 讓規則「看得見」 |
| 不在迴圈改 `.uasset` | `.umap`／Blueprint 由人（或 MCP）組 |
| 玩法延伸 backlog | 見 `GAMEPLAY_SLICE` §7（敵人 P4–P7 已勾、待 PIE 步驟 10；**U9 Spec 已綠、待 PIE 步驟 11**） |

---

## 勾選紀錄（可手寫日期）

| 日期 | 完成至步驟 | 備註 |
|------|------------|------|
| 2026-08-12 | 9B + P1–P3／P8–P11 + G1 | 物品雙閘過；G1=`GS_*`+`GS_LotPad`；下一刀 **P4** |
| 2026-08-12 | 7–9B + P10 + G1 | 選格／加油站（`GS_*`+燈）過；下一刀曾為 **P1** |
| 2026-08-12 | 8 + 9B | PIE 可移動；C++ DevCharacter／GameMode |

---

## 變更紀錄

| 日期 | 說明 |
|------|------|
| 2026-09-10 | **U5** 體力歸零未出 popup：UE 5.8 PC 預設不 Tick；已開 Tick + 角色側偵測。驗證：血條空 → 「體力歸零」＋10 秒倒數 |
| 2026-08-12 | G1 權威地坪 `GS_LotPad`（避開 WP 地景預覽／PIE 高度不一致）；焦點 **P4+** |
| 2026-08-12 | G1 改多實例還原；焦點曾為 **P1**；勿巨型 BP |
| 2026-08-12 | G1 `GasStationGraybox` @ 原點；焦點曾改 P1 |
| 2026-08-12 | P10 PIE 過；焦點曾改 G1 加油站灰盒 |
| 2026-08-12 | PIE 移動通過；步驟 6／8／9B 勾完；曾卡步驟 7 Pickup |
| 2026-08-12 | 勘誤：步驟 5 MCP BP 非 Character；總覽改回待重做；標明 8 曾跳步試 PIE |
| 2026-08-11 | 初版：彙整先前說明步驟 1–9，全部標待執行以便追蹤 |
