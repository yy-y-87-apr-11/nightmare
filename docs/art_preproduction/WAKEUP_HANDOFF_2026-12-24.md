# Nightmare 睡醒交接 — 美術優化第 0–4 批（2026-12-24 夜間）

> 你睡前說「能做的先做，其他之後再補」。這一晚逐批做完第 0–4 批，全部 build／tests／acceptance／抓圖自驗兩輪以上，**未 commit、未 push**，等你 PIE 一次確認整批。
> 盤點時間：2026-12-24 清晨。遠端身分已確認 `laptop-1kvutb9r\nightmare-agent`，Editor 未開啟。

## 一句話結論

場景燈光、HUD A+B+C、GASP 八方向動畫、自製血跡 decal 都已進遊戲並通過自動驗證；剩下的是你 PIE 判讀手感與觀感，加上三件只有你能做的事：Epic MetaHuman 授權、Launcher 下載素材、霧 StartDistance 拍板。

## 做了什麼（第 0–4 批）

### 第 0 批：前置與盤點
- 素材門檻清冊 `docs/ART_PREPRODUCTION_TRACKING.txt`（已用／候選／阻塞、授權／版本／帳號／效能／風格門檻全數列管）。
- GASP 盤點 `docs/art_preproduction/gasp_inventory.md`：UE 5.8、Content 3,898 檔；有八方向 walk/run/crouch、idle、jump/fall/land、aim offset；**沒有** reload、pickup/use、武器射擊、hit、death、獨立 dodge roll（這些靠 MC Sample 或自製）。
- GASP→現行倖存者 retarget 原型端到端驗證可行（新建 IK Rig + RTG）。
- ⚠️ 重要教訓：`AssetTools.migrate_packages` 不可控，曾遞移拉入 974 檔約 841MB，已全數刪除並驗證既有檔完好。之後 GASP clips 一律走有界檔案複製 + rename。

### 第 1 批：場景燈光／材質／陳設統一
- 冷月光微升、暖琥珀燈池分區（Hotel／CommonHouse 室內左右池、後院西側燈籠），室內不再單一爆白＋黑角。
- PostProcess 回落：飽和、對比、vignette、grain、fringe、曝光全面往「看得清但不洗白」調。
- pale dust／污漬／水窪／枯草皮圓盤縮減，街道邊加 ISM 草叢破平板邊；物品標籤縮小去霓虹。
- 霧 density 0.50 未改。**查證：實際 StartDistance=250cm，與你先前定案的 0 不符**（250 是 12-23 地面批加的近距離清晰泡泡）。本批沒擅自改，只加深霧色降洗白，等你拍板（見下方待辦 5）。

### 第 2 批：HUD／選單／結算 A+B+C（你拍板的混合版）
- A 旅店清冊式：左下體力＋3 格物品＋預留格、左側隊友列、右下彈匣刻度、上方細長時鐘。
- B 血月圓章：月相＝回合進度，用於時鐘、階段公告、選單、結算封印。**來源：原創程序繪製，非 ZBrush。**
- C 淡出邏輯：平靜時透明度 0.80，低體力／彈匣低／敵人多／隊友危險時 pin 1.0。
- 選單加血月、操作提示、西部天際線剪影；結算加血月封印＋內框。舊 ZBrush 荊棘 divider 在 UI 尺寸像綠色刮痕，已退役改程序黃銅線。

### 第 3 批：角色動畫 GASP 八方向整合
- 倖存者 locomotion 換成 Epic GASP Neutral 八方向 walk/run + idle + fall/land，retarget 到現行 MakeHuman 骨骼；**橫移／後退不再播前進 clip**。
- 上半身烘焙既有 CC0 Aim 姿態（雙手持槍瞄準不變），下半身 GASP mocap；root motion 關閉、CMC 擁有位移、play rate 依量測 clip 速度。
- Roll 維持 RollTuck（GASP 無 dodge roll）；reload 無 clip（維持瞄準姿態＋計時）；crouch idle 已載入但無蹲下輸入，只供 preview，沒偷渡玩法。
- 資產只在 agent clone 本地（gitignored）；fresh clone 無資產時逐分支 fallback 舊 clip，行為與整合前一致。

### 第 4 批：自製血跡／污垢 decal＋物品呈現
- 8 種血跡／污垢＋物品光環，**全原創程序生成**（Python/Pillow，CC0 自製，源 PNG 在 `ThirdParty/CC0/SelfMadeDecals/`）。沒用被拒的個人使用 Fab Blood Decals、沒用 Megascans、沒用 ZBrush。
- 場景放置 25 個（門檻／室內／街道／巷子／後院／外牆），只投影不改碰撞／玩法。
- 物品加地面光環 decal＋柔和 glow＋標籤 17m 外隱藏，未改數值與 spawn。
- 血跡在濃霧＋暗地面上偏克制偏淡，是否剛好等你 PIE 判。

## 截圖（先看這幾張）

本機 repo `captures/` 下（抓圖上限 888×500 或 1280×720，**非真 1080p**）：

| 批次 | 先看 |
|------|------|
| 第 1 批場景 | `captures/batch1_r4/`（backyard／hotel_exterior／street 最終版）；`batch1_r3/` 有室內與物品標籤 |
| 第 2 批 HUD | `captures/batch2/batch2_hud.png`、`batch2_menu_v2.png`、`batch2_settlement_v2.png`、`batch2_announce.png` |
| 第 3 批動畫 | `captures/batch3/batch3_gasp_run8_r2.png`（八方向 run 列）、`batch3_gasp_states_r2.png`（idle/crouch/fall/land） |
| 第 4 批 decal | `captures/batch4_r2/contact.png`、`batch4_r2_item_labels.png`；接觸表 `docs/art_preproduction/selfmade_decals_contact.png` |

## 證據（最新一輪，涵蓋全部批次）

第 3 批是最後整合的，最新 log 在它之後，涵蓋第 1–4 批全部程式碼，不需重跑：

- **Build**：成功，`build_20261224_054502`（exit 0，164 秒，NightmareEditor Win64 Development）。
- **Automation Tests**：203 項，fail 0（`test_20261224_054502`，含新增 GASP／HUD spec）。
- **Acceptance**：38/38（`acceptance_20261224_054840`，含 roll／jump／landing／reload／hover 射擊契約）。
- 各批自己的 build／tests／抓圖紀錄在 `docs/ART_PREPRODUCTION_TRACKING.txt` 末節。
- 材質編譯：最新 capture log 無 ground material compile error、無 Failed to compile。

## 效能／打包盤點（本輪新增）

### Content 體積熱點（agent clone，總計 2,312 檔／5,242 MB）
| 目錄 | 檔案 | 大小 | 備註 |
|------|------|------|------|
| `StonePineForest` | 457 | 3,137 MB | ⚠️ 佔 60%；最大單檔是它的範例地圖（108／94／81／69 MB）。實際引用未核實，打包前必須查 cooked 是否拖入 |
| `WesterTown` | 430 | 1,229 MB | 現行場景主素材，Fab 本地 |
| `sA_Megapack_v1` | 571 | 482 MB | 實際引用未核實 |
| `Art` | 555 | 312 MB | 本專案美術資產 |
| `Advanced_AI_SpawnSystem` | 66 | 35 MB | 非美術主素材，引用未核實 |

### 本輪新增資產體積
- GASPPrototype：65 檔／44.5 MB（SourceUEFN 24.8、RetargetedSurvivor 14.6、RetargetedSurvivorAim 5.0、Rigs 0.1），全 gitignored 只在 agent clone。
- 自製 decal：UE 資產 36 檔／9.5 MB；源 PNG 本機 9 MB。
- MetaHuman SurvivorPrototype：1 檔／9.5 MB（未組裝，見待辦 2）。

### 效能指標（誠實界線）
- 本輪**沒有**新的 PERFCAP 量測；最近一次是 2026-12-23 的 888×500：backyard avg 15.36ms、p95 18.14ms，spawn avg 17.02ms。
- 本輪新增負載：5 盞無影點光、25 個 decal、物品光環 decal、GASP clips。量級小，但**真 1080p PIE 幀時間未驗**，不能宣稱流暢度已確認。
- 載入卡頓（Western 資產曾 40–67 秒）與 cooked 體積未在本輪處理，屬第 5 批。

### 已知警告
- ⚠️ 武器材質缺 Nanite usage flag（3 個 bolt_action_rifle 材質）＋瞄準鏡 translucent 材質用在 Nanite mesh 上：log 明示「Default Material will be used in game」，即遊戲中步槍可能變預設灰材質。既有問題、非本輪引入，待修（補 usage flag 或關 Nanite）。
- decal_blend_mode protected 預設值 warning（第 4 批 log），無功能影響跡象，待確認。
- 排程殘留 `NightmareBatch1Cap4`（原定今晚 23:59 重跑第 1 批抓圖）已確認是我們的並刪除，查詢驗證已不存在。

### Repo 狀態（未 commit／未 push）
- 本機：分支 `fix/pie-contract-alignment`，22 個已追蹤檔修改（+1,437／−118），另有未追蹤腳本／文件／ThirdParty／captures。
- agent clone：同名分支但 HEAD 是較舊的 `80b7f99`（本機已到 `fed2073`），47 個修改＋155 個未追蹤。**兩邊未對齊**，commit 前需先決定同步策略，不可直接覆寫。

## 來源誠實總表

| 項目 | 真實來源 |
|------|----------|
| 八方向動畫 | Epic GASP mocap retarget；上半身 CC0 Aim 姿態烘焙；非 AnimBP／Motion Matching |
| 血月圓章、HUD 線條 | 原創程序繪製，非 ZBrush |
| 血跡／污垢 decal | 原創程序生成（Python/Pillow），CC0 自製；非 Fab、非 Megascans、非 ZBrush |
| 場景建築／道具 | Western Desert Town（Fab，本地）＋ Poly Haven／ambientCG CC0 |
| 哥德浮雕母題 | ZBrush 實跑 OBJ；Height/Normal 為 OBJ 渲染，非 ZBrush 內烘焙 |
| MetaHuman 倖存者 | 只有 preset 複製的 SurvivorPrototype，未 auto-rig／未組裝，**不是可用角色** |

## 你醒來後要做的（優先序）

1. **PIE 一次確認整批**（最重要）：開 agent clone 專案 PIE，判讀——
   - 移動手感：八方向切換 pop、backpedal／strafe run 的 foot sliding（play rate 1.51–1.77）、idle 重心與瞄準上半身僵硬程度、fall/land 切換時機。
   - HUD：真 1080p 可讀性、淡出透明度體感、隊友列、低體力／換彈即時狀態；選單天際線存在感；結算面板觀感。
   - 場景：整體亮度／飽和、HOTEL 招牌是否過曝、室內燈池是否漏光、後院／街道觀感、血跡濃淡、物品光環脈動、標籤 17m 隱藏是否影響找物。
   - 幀時間：真 1080p 是否卡（這是效能判斷的依據）。
   - PIE 確認後我才 commit／push 里程碑。
2. **Epic MetaHuman 授權**：SurvivorPrototype 卡在 auto-rig／texture 的 Epic 帳號授權。請用主帳號開 Editor 登入 Epic（或核准 device auth），之後我重跑組裝並與現行倖存者同場景對照。
3. **Launcher 下載／加入素材**（已在收藏庫、你確認支援 5.8）：Dekogon Old West VOL.1–6、MC Sample Animation Pack、20 Free Dirt & Grime Decals。下載或建素材專案後我精選 migrate（優先 VOL.1 室內家具、VOL.5/6 小鎮道具；MC 補 zombie／combat／interaction clips）。
4. **加入 Megascans 血跡 decal**（可商用、寫實掃描，取代被拒的個人使用包；自製版已先頂上，這是升級選項）：
   - High Velocity Blood Spatter：https://www.fab.com/listings/d46a6c4f-8f65-444b-ac37-bcd2062a9663
   - Hand Smear：https://www.fab.com/listings/c7c2c077-6765-4e8a-97f5-fc7222bb5c75
   - Blood Stain 0.25m：https://www.fab.com/listings/b28be71e-db27-4b90-b822-3586319d8455
   - Blood Stain 1x1m：https://www.fab.com/listings/1417c4cc-409a-40ef-999d-8dc0f607ffee
   - Blood Drops：https://www.fab.com/listings/104cbcce-f9d7-4b90-a0c9-ac22f67950c9
5. **霧 StartDistance 拍板**：現行 250cm vs 定案 0。PIE 時感受近距離清晰泡泡要不要保留；要回 0 我另批處理並抓圖對照。density 0.50 本身若太濃，折衷區間 0.25–0.35 仍待你判。

## 風險／未驗證

- 真 1080p PIE 幀時間、720p／21:9／16:10 HUD 可讀性：未驗。
- 真人多人 simulated proxy 動畫、隊友列真人資料：未接／未驗（目前只有 NPC companion 資料）。
- cooked 體積與載入時間：未量測；StonePineForest／sA_Megapack 實際引用未核實，可能拖大打包。
- 步槍 Nanite 材質警告可能讓遊戲中步槍變灰，待修後抓圖確認。
- 若之後換 MetaHuman，本輪 GASP SVA 資產為拋棄式（整合程式結構可沿用）。
- 音樂仍復古擱置（你的原判），不在本輪完成宣稱內。
- 既有未解：LFS 物件缺失、`Restore-AgentSsh.ps1` 未實跑、雙機 Steam 實測、背包 Server RPC、正式 AppId。
