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
- [x] 敵人：Hover（俯身游泳姿態、青色光暈）／Walk（直立 Shamble）一眼可辨；準心收斂＋彈丸掃掠，飛行敵人可射（使用者 PIE 確認；acceptance hover 檢查間歇 flake 未根治）。
- [x] 物品：醫療箱／鏽罐／噴霧罐 CC0 模型、增益綠減益紅標籤、背包 3 格、撿用 toast；分區分散生成（最小間距 6m、室內上限）。
- [~] 隨機物品加倍兩次（2026-12-23）：存活上限 10→20→40、開局 3→6→12、生成間隔 3–8s→1.5–4s→0.75–2s、150 秒空投 6→12→24、室內上限 3→6→12（室內啟動門檻 16）；40 個時 6m 最小間距改以 128 次取樣＋最遠候選 fallback 維持分散，待 PIE 判讀密度。
- [x] NPC 隊友：首頁 0–3 人（隊伍上限 4 含真人）、生存優先序（撿用＞逃離＞攻擊）、障礙／定期跳躍、頭頂標籤＋HUD toast、真人加入取代 NPC 槽位。
- [x] 持槍射擊：CC0 栓動步槍、雙手瞄準姿態、槍口閃光／後座／命中標記；翻滾蜷球（xQc 式四肢收攏）；跳躍骨骼動畫（屈膝／擺臂／收腿／落地緩衝）；人物永遠面對滑鼠（防彈道穿身），橫移仍播前進 clip（無 strafe clip）。
- [~] 換子彈模組（2026-12-23，commit e0654dc）：彈匣 8 發、右鍵換彈匣 1.6 秒、彈匣總量不管（無限備彈）、HUD 彈匣計數，待 PIE 判讀節奏。

### 場景／美術
- [S] 加油站／Route 66 霓虹場景已被取代：2026-12-22 使用者要求收掉加油站（風格不一致），改兩間西部木造建築為中心。
- [x] 現行場景：Hotel 1.0 原尺寸（全 WesternDesertTown 套件最大，287.3m²；9 棟全量測過，Church／Saloon／Sheriff 皆較小）＋CommonHouse1，場地 54×44m（面積約 2 倍）、北側後院（split-rail 圍欄、木造水塔、井、木柴、晾衣、菜園、馬廄棚、燈籠）、圍籬邊界出不去、兩棟可進出（門可開）。
- [x] 濃霧定案：density 0.50、StartDistance 0（約 10m 能見度，使用者 2026-12-20 確認「非常好」；後續批次不得悄悄改動，西式場景批曾誤改 0.012 已還原）。太濃的折衷區間 0.25–0.35 待使用者判讀。
- [x] 首頁／HUD 哥德化：ZBrush 實跑五母題（PointedArch／RoseWindow／ThornVine／BloodDrop／HudCorner）匯出 OBJ、匯入 UE 浮雕；誠實界線：Height／Normal 是 `Scripts/render_gothic_maps.py` 從 ZBrush OBJ 正投影渲染，非 ZBrush 內烘焙；手工雕刻細節未驗證。選單背景程序動態霧流／燭光／塵埃（存在感弱，待判讀）。
- [x] 字型：Pirata One／Cinzel／Noto Serif TC 子集（OFL）；新增 UI 中文字後須重建子集，否則豆腐字（已發生過並修復）。
- [~] 地板材質／遠景（2026-12-23）：分區地面材質（WesterTown soil/terrace 本地＋CC0 asphalt/concrete fallback）、340m 遠景土面蓋棋盤格、ISM 遠景環（cliff/pillar/distant rock、枯樹、灌木 178 instances）＋ZBrush 實跑 RockCluster/RubbleSlab/MesaSilhouette（OBJ 1.4–3.0MB，UE 匯入 /Game/Art/Terrain，材質 WesterTown rock 本地）；參考 L4D2 Chernobyl 地圖頁手法不抄素材。建築偏暗仍待 PIE 判讀。
- [~] 地面細節／枯草皮（2026-12-23 晚，fixr8）：根因查明——程序材質在 game 未編譯（Saturate 節點、ComponentMask 輸入名錯誤、缺 ISM/Nanite usage flag）→ UE Default Material 棋盤格，草皮/污漬一直是棋盤平面。修：world-space 程序地面材質 M_GroundSoil/Street/Path/WoodWorld（無 UV tiling）、radial alpha 改純算術節點、usage flags 全開、connect 失敗 log；枯草皮 masked 重建 500 片（220–460cm）＋500 Fab bush tufts（錐體版像派對帽已移除）。驗證：build 成功、Tests 197 LOGIC GATE SUCCEEDED、Acceptance 38/38、抓圖 fixr5–r8 校兩遍以上，棋盤格消失、污漬/車轍/草叢可見，草皮在濃霧玩家視角仍偏含蓄待 PIE 判讀；霧 density 0.50、StartDistance 250 待判讀。武器材質缺 Nanite usage flag 同類問題未修。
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
