# Nightmare — 進度與待辦總覽（2026-12-23）

> 本檔是 docs/ 全部 idea／todo 的盤點彙整：已完成、已被取代、仍待辦、待使用者決策分開列。
> 細節仍以各專門文件為準；本檔只做索引與現況對照，避免舊清單誤導。
> 狀態圖例：`[x]` 已完成並驗證　`[~]` 已實作待 PIE／部分驗證　`[ ]` 未做　`[S]` 已被後續決策取代

## 1. 目前進度（到 2026-12-23 晚間）

最終目標：上架 Steam、可多人遊玩（2026-12-20 使用者拍板）。目前仍是 MVP。

### 玩法／回合
- [x] 300 秒完整回合：探索（0–60）→升壓（60–150）→150 秒空投事件→狂潮（150–240）→最後防線（240–300），surge burst（60/105/150/195/240/270）、階段大字 announcement＋常駐倒數計時器＋階段名、階段 cue 音效加長加厚。
- [x] 勝負結算：體力歸零 latch（治療不能復活）、全員歸零失敗優先於勝利、時間到勝利 popup、評級 S/A/B/C＋分數／擊殺／撿物／存活隊友。
- [~] 結算畫面精緻化（2026-12-23）：哥德面板、結構化欄位（標題／副標／評級／統計／倒數句／雙按鈕全在面板內），待 PIE 判讀。
- [~] 美術第 3 批角色動畫 GASP 八方向整合（2026-12-24 夜間）：Epic GASP Neutral walk/run 八方向 + idle/crouch idle/fall/land retarget 到現行倖存者，上半身烘焙既有 Aim 姿態、root track 烘焙常數原地播放（CMC 位移、play rate 依量測 clip 速度）；資產只在 agent clone gitignored，fresh clone 無資產逐分支 fallback 舊 clip。Roll/reload/aim 契約不變，crouch 僅 preview（無蹲下輸入）。Build 成功、Tests 203 fail 0、Acceptance 38/38、八方向與狀態列抓圖校兩輪（root lock 沉身已修正）；foot sliding/sector pop/手感待 PIE。未 commit/push。細節見 ART_PREPRODUCTION_TRACKING.txt 末節。
- [~] 美術第 2 批 HUD／選單／結算 A+B+C（2026-12-24 夜間）：左下清冊（體力／3 格物品＋預留格／狀態圖示）、左側隊友列、右下彈匣刻度、上方細長時鐘＋血月圓章（月相＝回合進度）、C 淡出邏輯（平靜 0.80、緊急 pin 1.0）；選單加血月／操作提示／西部天際線，結算加血月封印＋內框。Build 成功、Tests 通過（fail 0）、Acceptance 38/38、抓圖校兩輪（888×500 上限）；真 1080p 可讀性、淡出體感、真人隊友列待 PIE。未 commit/push。細節見 ART_PREPRODUCTION_TRACKING.txt 末節。
- [x] 敵人：Hover（俯身游泳姿態、青色光暈）／Walk（直立 Shamble）一眼可辨；準心收斂＋彈丸掃掠，飛行敵人可射（使用者 PIE 確認；acceptance hover 檢查間歇 flake 未根治）。
- [x] 物品：醫療箱／鏽罐／噴霧罐 CC0 模型、增益綠減益紅標籤、背包 3 格、撿用 toast；分區分散生成（最小間距 6m、室內上限）。
- [~] 隨機物品加倍兩次（2026-12-23）：存活上限 10→20→40、開局 3→6→12、生成間隔 3–8s→1.5–4s→0.75–2s、150 秒空投 6→12→24、室內上限 3→6→12（室內啟動門檻 16）；40 個時 6m 最小間距改以 128 次取樣＋最遠候選 fallback 維持分散，待 PIE 判讀密度。
- [x] NPC 隊友：首頁 0–3 人（隊伍上限 4 含真人）、生存優先序（撿用＞逃離＞攻擊）、障礙／定期跳躍、頭頂標籤＋HUD toast、真人加入取代 NPC 槽位。
- [x] 持槍射擊：CC0 栓動步槍、雙手瞄準姿態、槍口閃光／後座／命中標記；翻滾蜷球（xQc 式四肢收攏）；跳躍骨骼動畫（屈膝／擺臂／收腿／落地緩衝）；人物永遠面對滑鼠（防彈道穿身）；橫移/後退已由第 3 批 GASP 八方向 clip 接手（agent clone 本地資產，缺檔 fallback 前進 AimWalk）。
- [~] 換子彈模組（2026-12-23，commit e0654dc）：彈匣 8 發、右鍵換彈匣 1.6 秒、彈匣總量不管（無限備彈）、HUD 彈匣計數，待 PIE 判讀節奏。

### 場景／美術
- [S] 加油站／Route 66 霓虹場景已被取代：2026-12-22 使用者要求收掉加油站（風格不一致），改兩間西部木造建築為中心。
- [x] 現行場景：Hotel 1.0 原尺寸（全 WesternDesertTown 套件最大，287.3m²；9 棟全量測過，Church／Saloon／Sheriff 皆較小）＋CommonHouse1，場地 54×44m（面積約 2 倍）、北側後院（split-rail 圍欄、木造水塔、井、木柴、晾衣、菜園、馬廄棚、燈籠）、圍籬邊界出不去、兩棟可進出（門可開）。
- [x] 濃霧定案：density 0.50、StartDistance 0（約 10m 能見度，使用者 2026-12-20 確認「非常好」；後續批次不得悄悄改動，西式場景批曾誤改 0.012 已還原）。太濃的折衷區間 0.25–0.35 待使用者判讀。
- [x] 首頁／HUD 哥德化：ZBrush 實跑五母題（PointedArch／RoseWindow／ThornVine／BloodDrop／HudCorner）匯出 OBJ、匯入 UE 浮雕；誠實界線：Height／Normal 是 `Scripts/render_gothic_maps.py` 從 ZBrush OBJ 正投影渲染，非 ZBrush 內烘焙；手工雕刻細節未驗證。選單背景程序動態霧流／燭光／塵埃（存在感弱，待判讀）。
- [x] 字型：Pirata One／Cinzel／Noto Serif TC 子集（OFL）；新增 UI 中文字後須重建子集，否則豆腐字（已發生過並修復）。
- [~] 地板材質／遠景（2026-12-23）：分區地面材質（WesterTown soil/terrace 本地＋CC0 asphalt/concrete fallback）、340m 遠景土面蓋棋盤格、ISM 遠景環（cliff/pillar/distant rock、枯樹、灌木 178 instances）＋ZBrush 實跑 RockCluster/RubbleSlab/MesaSilhouette（OBJ 1.4–3.0MB，UE 匯入 /Game/Art/Terrain，材質 WesterTown rock 本地）；參考 L4D2 Chernobyl 地圖頁手法不抄素材。建築偏暗仍待 PIE 判讀。
- [~] 地面細節／枯草皮（2026-12-23 晚，fixr8）：根因查明——程序材質在 game 未編譯（Saturate 節點、ComponentMask 輸入名錯誤、缺 ISM/Nanite usage flag）→ UE Default Material 棋盤格，草皮/污漬一直是棋盤平面。修：world-space 程序地面材質 M_GroundSoil/Street/Path/WoodWorld（無 UV tiling）、radial alpha 改純算術節點、usage flags 全開、connect 失敗 log；枯草皮 masked 重建 500 片（220–460cm）＋500 Fab bush tufts（錐體版像派對帽已移除）。驗證：build 成功、Tests 197 LOGIC GATE SUCCEEDED、Acceptance 38/38、抓圖 fixr5–r8 校兩遍以上，棋盤格消失、污漬/車轍/草叢可見，草皮在濃霧玩家視角仍偏含蓄待 PIE 判讀；霧 density 0.50、StartDistance 250 待判讀。武器材質缺 Nanite usage flag 同類問題未修。
- [~] 美術第 4 批自製血跡/污垢 decal＋物品呈現（2026-12-24 夜間）：原創程序 CC0 decal 8 種（噴濺/滴流/血池/拖痕/手印抹痕/腳印/乾污/污垢條紋，Python/Pillow 生成、非 Fab 個人使用包/非 Megascans/非 ZBrush）匯入 deferred decal 材質，場景放置 25 個（門檻/室內/街道/巷子/後院/外牆）；物品加地面光環 decal＋柔和 glow＋標籤距離隱藏/縮放，未改數值與 spawn。Build 成功、Tests 200/200、抓圖校兩輪（血跡克制偏淡待 PIE 判讀）。未 commit/push。細節見 ART_PREPRODUCTION_TRACKING.txt 末節。
- [~] 美術第 1 批場景燈光／材質／陳設統一（2026-12-24 夜間）：只用既有 Western/CC0/ZBrush/程序素材，Dekogon/MC/decals 未下載、Megascans 血跡未加入；冷月光/SkyLight 微升、暖琥珀燈池分區（Hotel/CommonHouse 室內左右池、後院西側燈籠）、PostProcess 飽和/對比/vignette/grain/fringe/曝光回落、pale dust/stain/水窪/枯草皮圓盤縮減、街道草叢破平板邊、物品標籤縮小去霓虹。霧 density 0.50 未改；實際 StartDistance=250cm 與定案 0 不符已查證（capture log `WESTERN fog density=0.500000 startDistance=250.000000`），本批未改 StartDistance、只加深 inscattering，待 PIE 判讀。驗證：build 成功（build_20261224_042714）、Tests LOGIC GATE SUCCEEDED（test_20261224_042714）、Acceptance 38/38（acceptance_20261224_042903）；抓圖 r1/r2/r3 校三輪（hotel exterior/interior、common interior、backyard、street、item labels，室內/後院用 first-person proof frame 避免 spring arm 壓縮）；r3 後院/街道 pale disc 仍明顯，再縮 turf/dust/水窪複拍受影響視角。未 commit/push；真 1080p 幀時間、室內漏光、招牌過曝、霧 StartDistance 待 PIE。細節見 ART_PREPRODUCTION_TRACKING.txt 末節。
- [~] 美術第 0–4 批睡醒交接（2026-12-24 清晨）：`docs/art_preproduction/WAKEUP_HANDOFF_2026-12-24.md` 總覽批次成果、截圖、證據、效能/打包盤點（Content 5,242MB，StonePineForest 佔 60% 引用未核實）、來源誠實與使用者待辦優先序（PIE 整批確認、MetaHuman Epic 授權、Dekogon/MC/Dirt 下載、Megascans 血跡、霧 StartDistance 拍板）。未 commit/push。
- [~] 效能（2026-12-23）：小物件不投 VSM 影、occluder/距離場關、cull distance、遠景 ISM 一 draw/型；PERFCAP（888×500 上限）backyard avg 15.64→15.36ms、p95 18.78→18.14，spawn avg 16.65→17.02（載入尖峰），真 1080p PIE 未驗。
- [ ] 卡頓：初步傾向設定負載（Lumen／VSM／體積霧／全 Movable CastShadow／零 cull distance），非電腦太差（RTX 3060 Laptop）；RenderOffScreen 抓圖限 888×500，真 1080p PIE 幀時間未驗，優化項待實測後決定。

### 音樂／音效
- [~] 音樂 v2（物理建模弦樂／鋼琴／ostinato／心跳，三軌：選單／遊戲／倒數）＋11 個原創 SFX；使用者 2026-12-22 判「聲音仍復古先擱置，之後找工具生成音樂匯入」——此項掛著，勿當已解決。

### 多人／Steam（細節見 MULTIPLAYER_STEAM.md）
- [x] 階段 1–2：找房介面（建房／搜尋／加入／關鍵字過濾）、Steam Session 測試 AppId 480、SteamSockets Relay、host 權威、沒血變觀察者飄浮無能力、全滅才 popup。
- [ ] 雙機 Steam 實測（找房／加入／Relay／同步手感）：需 standalone／packaged build 兩台登入 Steam，未做。
- [ ] 背包／撿取／使用 Server RPC 化（目前 client 本機邏輯不在 host 權威內）。
- [ ] 斷線處理、中途加入邊界、好友邀請 overlay、正式 AppId（需使用者 Steam 開發者帳號／上架費／商店素材審核）。

### 基建／驗證
- [x] 遠端 UE 節點：Tailscale＋SSH，`nightmare-agent` 標準使用者、最小權限；每次連入先 `whoami` 確認 `laptop-1kvutb9r\nightmare-agent`。
- [x] ZBrush agent 實跑授權：`D:\DDD\ZBrush 2022\VMEM\ZBrushData2022` 給 agent Modify（只寫 scratch）；批次流程已驗證，之後更多物件自己做。未實跑的工具絕不以程序版改名充數（2026-12-22 事件後定案）。
- [x] 驗證節奏：整批做完→build→Automation Tests→acceptance→抓圖校兩遍→使用者 PIE 一次；push 只在使用者 PIE 確認或明說之後，不把 push 當存檔點。
- [ ] `Restore-AgentSsh.ps1` 未在 Windows 實跑驗證（使用者要求之後提醒）。
- [ ] fork 上數百個 Git LFS 物件缺失，fresh clone 拿不全專案，待補推修復。
- [ ] Fab 素材只留 agent clone 本地（gitignore），不可 commit 公開 repo；CC0 可進 repo。Fab 限時免費使用者已領（2026-12-22 確認，不用再追蹤）；Launcher 加 `CreatedProjectPaths` 後已可看到 agent 專案。

## 2. docs/ 盤點（每份文件的現況）

| 文件 | 管什麼 | 現況 |
|------|--------|------|
| `PROGRESS_AND_BACKLOG.md`（本檔） | 進度＋待辦總覽 | 2026-12-23 新增，為現行索引 |
| `SESSION_HANDOFF.md` | 新 session 交接 | 內容停在 2026-12-22 夜間 Route 66 批；其後進度以本檔 §1 為準 |
| `GAMEPLAY_SLICE.md` | 單人玩法規則＋§7 backlog | §7 的 G/P/U/C 項目幾乎全 `[x]`；U9 色塊 HUD 清單已被哥德 HUD 取代 `[S]`；開局物品 3 個的契約已改 12 個（加倍兩次） |
| `MULTIPLAYER_STEAM.md` | 多人／Steam 設計與 §8 待辦 | 階段 1–2 已實作；§8 未勾項即 §1 多人未做清單 |
| `L4D2_STYLE_ART_PLAN.md` | L4D2 寫實美術企劃 | 風格基準仍有效（寫實、倖存者暖色／感染者灰綠、卡通不可充數）；加油站場景部分已被西部木造建築取代 `[S]`；§13 PIE 清單多數已被後續批次覆蓋 |
| `EDITOR_DEV_SETUP.md` | Editor 組裝步驟 | 歷史組裝紀錄；現行場景由 runtime ArtSubsystem 生成，不再靠手動組裝 |
| `SETUP_PHASES.md` | 環境／編譯分段清單 | 歷史基建紀錄，階段 A–F 已走完 |
| `REMOTE_UE_NODE.md`／`WINDOWS_AGENT_ACCOUNT.md` | 遠端節點／agent 帳號 | 仍有效，授權邊界以此為準 |
| `UNREAL_MCP.md` | UnrealMCP 啟用 | MCP 只綁 127.0.0.1:55557；遠端使用需另議綁定／防火牆，未授權 |

## 3. 仍待辦（彙整，依性質）

### 玩法／手感（待 PIE 判讀後調整）
- [ ] 狂潮／階段進入體感是否夠（announcement＋cue 已加強，界線感待確認）
- [ ] 濃霧 0.50 是否太濃（折衷 0.25–0.35）
- [ ] 物品加倍後密度／分散感；隊友室內路徑（室內物品上限已放寬到 12）
- [ ] 橫移 strafe 動畫 clip（目前前進 clip 橫移）
- [ ] Walk 敵人爬樓梯／找路（未做；Hover 已可升樓層、觸碰有 Z gate）
- [ ] NPC 實際生存率、Speed／Jump 觸發平衡、囤物平衡、NPC 體力歸零行為定義
- [ ] 選單背景動態存在感加強；後院地面視角觀感（抓圖曾因 GPUCrash／SSH 中斷未取得）

### 美術優化前置（2026-12-24）
- [x] 美術方向定案草案：月霧西部哥德生存恐怖；L4D2 管可讀性、血源詛咒管哥德語彙、惡靈古堡管寫實材質與物品呈現。
- [x] `docs/ART_PREPRODUCTION_TRACKING.txt`：已用/候選/阻塞素材、Fab 收藏庫截圖盤點、授權/版本/帳號/效能/風格門檻全數列管。
- [x] `docs/HUD_REDESIGN_BRIEF.md` 與 `docs/art_preproduction/hud_layout_options.png`：A 旅店清冊式（推薦）、B 血月儀表式、C 極簡獵人式三種 HUD 布局。
- [x] Game Animation Sample：已建立獨立專案 `D:\DDD\agent\GameAnimationSample`，agent 可讀（UE 5.8、約 6.95GB）；盤點中，只精選 migrate。
- [x] Dekogon Old West VOL.1-6、MC Sample Animation Pack、20 Free Dirt & Grime Decals：已加入收藏庫且使用者確認支援 5.8；尚未下載/加入 Nightmare。
- [ ] Blood Decals 免費版僅個人使用，不採用；改找可商用替代或自製。
- [~] MetaHuman Creator Core Data：已下載、plugin 已啟用、SurvivorPrototype 角色資產已建立；auto-rig/texture 需 Epic 帳號授權，agent device auth 待使用者核准或主帳號 Editor 處理。
- [ ] 繪圖/建模工具確認：使用者會再找 Blender/Substance/Photoshop/Krita 等；ZBrush 若成品粗糙或風格不一致，不勉強使用並明確回報。
- [x] 網路已恢復並連上 `nightmare-agent`，`whoami` 為 `laptop-1kvutb9r\nightmare-agent`；agent clone 有大量本地變更，施工前先對齊版本。
- [x] HUD 定案：A 旅店清冊式為主 + B 血月圓章 + C 淡出邏輯。
- [x] 角色替換授權：現行角色為 MVP，若有更好且風格一致者可直接替換。

### 角色／素材（待使用者決策）
- [ ] 感染者換 itch CC0 Scary Zombie 模型（需減面 264k→15–30k＋LOD、貼圖 4K→2K；AI 生成模型上 Steam 需申報；動畫建議用 Polyy CC0 clip retarget，勿用該包動畫檔）
- [ ] 倖存者維持 MakeHuman／換 MetaHuman／綁 Mint 兜帽模型，三選一未定
- [ ] 跳躍 clip 已有；玩家頭髮／頭部客製、左手完美貼合步槍護木未做
- [ ] 音樂生成工具尋找與匯入（聲音復古擱置項）

### 系統／發行
- [ ] 打包 standalone（單人流暢度／HUD 可讀性確認後）→雙機 Steam 找房實測
- [ ] 背包／撿取／使用 Server RPC；斷線／中途加入／邀請 overlay
- [ ] 正式 Steam AppId、商店頁素材、付費素材批准（需使用者）
- [ ] 效能續優（真 1080p PIE profile 後決定 Lumen／陰影降級；cull/投影/ISM 已做）
- [ ] 載入卡頓（Western 資產載入曾 40–67 秒）最佳化；cook／package 大小
- [ ] LFS 物件補推；`Restore-AgentSsh.ps1` 實跑驗證
- [ ] 特殊感染者變體（玩法契約／Spec 先行，之後再做）

## 4. 已被取代、勿再照舊清單做

- 加油站場景、Route 66 霓虹、GeneralStore 為核心店：已收掉，現行 Hotel＋CommonHouse1＋後院。
- U9 色塊 HUD 與其 PIE 勾選表：已被哥德 HUD（連續血條＋數值、物品圖示名稱）取代。
- 開局物品 3 個／上限 10：2026-12-23 加倍兩次為 12／40。
- 120 秒回合：已改 300 秒完整版。
- 程序繪製哥德裝飾充當 ZBrush：禁止；ZBrush 已可實跑，來源必須誠實標示。

## 5. 2026-12-25 更新（PIE 判讀中）
- [x] Commit `d3fb13c`（本機、未 push，119 檔）：HUD A+B+C、GASP locomotion、decals、霧 extinction/紅色調、音樂三段、地板/後院/血跡/槍修正。Fab/Epic 素材 gitignore 只留 agent clone。
- [~] 二樓物品：Hotel 二樓生成區（權重 10），二樓無存活物品強制下一顆上樓，trace 貼齊樓板；待 PIE。
- [~] 數字鍵 1/2/3 直接使用物品，移除選取+F 兩段式；HUD/toast 已改，待 PIE。
- [~] 紅色調再加強：inscattering 終點 (0.62,0.28,0.30)、月光 (0.86,0.54,0.58)，亮度約不變守無光害；待 PIE 體感。
- [~] 槍/血跡/結算音樂 fix3：槍座落右手腕下+護木往左手+右移；血跡噴濺縮 130cm 內移不伸出牆角；結算 dip 0.15s+靜默 1.10s+失敗 0.25/勝利 0.80。槍近拍/血跡斜角抓圖 GPU crash，待 PIE。
- 地板、後院 PIE 定案，不再動。MetaHuman 放很後面。
- 未驗證：真 1080p、整局霧/紅體感、多人 client 霧同步、音樂聽感、hover flake 未根治。

### 修改/驗證/回報 SOP（2026-12-25 使用者核准三級）
- 快速通道（參數/顏色/位置/音量）：只改、build、一張目標圖或一條 log，15 分鐘內回報，不跑全 tests/acceptance/對照矩陣。
- 一般批次（新功能/多項修正）：build+相關 tests+受影響 acceptance+目標抓圖，30–45 分鐘回報進度。
- 里程碑（commit/push 前、整批 PIE 前）：全 tests+acceptance+抓圖校兩遍。
- 原則：驗證強度跟 side-effect 風險成正比，不跟改動大小成正比；每批開始先講分級。

## 6. 2026-12-25 晚間更新（回朔重做持槍）
- Free Animation Pack rifle mocap 全身套用失敗：clip 帶 root travel、循環接合不乾淨，造成鏡頭跟不上、頭異常震動、左右後退回復 low-ready。教訓：mocap 只取上半身姿勢參考，不整支套全身；in-place 標示不保證無 root 位移，整合前先量 root travel 與 loop seam。
- 選擇性回朔到 `d3fb13c` 狀態：移除 mocap 載入／ADS 狀態機／pose crossfade／root-travel lock，保留二樓物品、數字鍵、紅色調、血跡地板化、結算音樂、霧 Extinction。GASP locomotion 恢復，走位／跳躍 PIE 確認正常。
- 槍位置修復（只動槍）：根因 GripRoot socket-attached hand_r 又被 world transform 驅動，位移疊加漂離雙手。修法 Tick 首次驅動 detach，純 world transform，握把點（X=-34cm）落 IK 右手腕、左手托護木、槍管水平。Build 成功，移動中穩定性待 PIE。
- 怪物／角色候選：JTW Monster Anim: Skeleton Thrall 只能個人使用，排除（Steam 商用不可）。Paragon: Revenant 當玩家角色候選（亡靈西部槍手），當敵方殭屍不吻合；5.8 支援未確認、不得用 Paragon 商標。Striated Patagium／Whirlwind_Phantom 為 AI 生成靜態模型，無骨骼，rigging 成本高。
- 模型／動作規則（2026-12-25 使用者明定）：先找現成可參考的（GASP／MC／Fab／參考圖），不要自己猜；翻滾是特例。

## 7. 2026-12-25 晚間 UI 重製批（進行中）
- [ ] 角色蹲下（使用者 2026-12-25 納入待處理）：GASP crouch idle 已載入僅 preview；待做蹲下輸入、八方向 crouch locomotion、capsule 高度、持槍握持、移動速度/射擊規則、NPC/多人同步。模型/動作先找現成（GASP crouch loops），不自己猜。
- [~] 選單/結算/HUD 美術風格重製：統一月霧西部哥德語彙（血月圓章、ZBrush 哥德母題、黃銅線、深色木/皮革面板、暖琥珀+冷月光），HUD 配置不重排（2026-12-25 定案），只精進材質/邊框/層級/一致性。Fab 資產只留 agent clone。

## PIE 判讀 2026-12-25 20:28
- 視角鎖死以槍為中心，穩到超過；跳躍/前後左右下半身自然。
- 血跡看不出來，變彩蛋（接受現況）。
- 霧+紅色調隨時間變化可以；卡頓歸因記憶體不足。
- 二樓物品出現、高度正確、可撿。
- 數字鍵直接使用 OK。
- 音樂先這樣不強求。
- 物品大字明顯，除非精緻化/重製物品先這樣。
- [ ] Reload 動畫（2026-12-25 納入待處理）：Free Animation Pack 無 reload；先找現成免費 UE5.8/UE5 Mannequin reload clip，授權乾淨，不自己猜。

## 8. 2026-12-26 打包（完整包基準 1,543.2MB）

- [x] 完整 Windows Shipping 包：`D:\DDD\agent\package-out\Windows`，**1,543.2MB／31 檔**（ucas 1,307.1MB、exe 163.1MB、DirectML＋ONNX 約 34MB、pak 10.8MB）。使用者已開包驗證：材質、音樂、文字都正常。
- 更正：先前 1,013.9MB 是**不完整包**，「1 GiB 以下」結論不成立。根因三件：(1) `AssetManagerSettings` 誤寫 `DefaultEngine.ini`，UE 只讀 `DefaultGame.ini`，`PAL_NightmareCook`（893 件）從未被掃描，字串載入資產（音樂/sfx/OldWest/WesterTown/UI/Decals）全未 cook，畫面靠程序 fallback 撐；(2) 字型是 loose file（`ThirdParty/Fonts/*.ttf`，程式直讀），未 stage 進包，選單/HUD/loading 文字全空白；(3) 驗收只看體積與啟動、沒查每類資產件數。
- 修復：`Config/DefaultGame.ini` 放 `AssetManagerSettings` label 掃描（`/Game/Map` AlwaysCook）＋保險 `DirectoriesToAlwaysCook` `/Game/Audio`、`/Game/UI`＋`MapsToCook=L_Dev`、IoStore/pak；字型 `DirectoriesToAlwaysStageAsNonUFS` 因路徑相對 Content 對專案根目錄 ThirdParty 未生效，改 `Scripts/package_minimal.ps1` 打包成功後確定性複製 4 支 ttf 進包。腳本：`package_closure_audit.py`、`package_cap_and_label.py`、`package_seeds.txt`、`package_minimal.ps1`。
- 完整性實查（IoStore 清單，非 log 推測）：music 三支＋sfx 25（Audio 32）、OldWest 241、WesterTown 714、UI 32、Decals 98。**打包驗收固定查每類資產件數，任一類 0 不算完成。**
- Cook 時間：完整 cook 1,661 件第一次 16 分 47 秒，在 1,645/1,661 因 Zen store 配額 507 Insufficient Storage 失敗（非磁碟滿）；加 `-nozenstore` 後增量重跑 3 分 53 秒成功。增量打包快，痛的是第一次全量。
- 清理：OldWest 未引用 975 檔刪除釋放約 11.4GB（FabLibrary 原始包保留），引用貼圖 cap 1024。
- [ ] 壓回 1GB（距 1 GiB 差約 519MB，未做）：貼圖 cap 512（WesterTown 714 項最大宗、效益最大、近看材質會糊）；停用 NNE/MetaHuman plugin 約省 34MB；shader archive SM5+SM6 只留 SM6 評估。
- 注意：`Content/Map/PAL_NightmareCook.uasset` 只在 agent clone，二進位未隨 snapshot push；fresh clone 需重跑 `package_cap_and_label.py` 重建 label，或另行補推。Fab 資產與字型二進位不進公開 repo。
- 玩家越界回收（2026-12-26 使用者回報：吃超級跳躍一跳出地圖回不來，隊友已有回收、玩家沒有）：玩家 Tick 追蹤界內落地安全位置（邊界內縮 120cm、空中不記錄），越界（X±2700、Y[-1900,2500] 外）或墜落地面下 300cm 時傳送回最後安全落地點（無紀錄回出生點）、地面吸附、清速度、2 秒冷卻；不改超級跳躍倍率。Log `PLAYER_RECOVERY`；抓圖序列 `NIGHTMARE_CAPTURE_PLAYER_RECOVERY=1`（界外→回收界內）；單元測試 `Nightmare.PlayerBounds`。
