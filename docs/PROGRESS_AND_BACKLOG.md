# Nightmare — 進度與待辦總覽（2027-01-01 里程碑 push）

## 2027-01-01 里程碑（晚）：特殊感染者＋敵人 1.5 倍全 merge 主線

- [x] 特殊感染者：瘦長人形 `Enemy_Entity_from_Spa` 跳躍／長手抓人，駝背觸手 `Alien_Apparition` 基本型走路（Fab Standard License，資產只留 agent clone 本地、gitignore 不入公開 repo，匯入腳本 `Scripts/import_fab_enemies.py` 可重生）。遠距蹲蓄力弧線撲、落地自爆傷害 1.5 倍；近距觸手伸長纏拖（不抱、避穿模）、方向鍵掙脫、隊友射擊打斷。
- [x] 附身特殊型：按住空白蓄力 1.2 秒滿自動跳、放開提前跳、距離 300–1800cm；左鍵觸手抓人拖走可移動；HUD LEAP 蓄力條＋CD＋落點預覽圈、落點避卡住區。
- [x] 特殊型 anchored 實體碰撞（比照廁所）：推不動、不疊頭、不刷新位置；拖行觸手長 320cm swept 分離。使用者 PIE 判「很棒」。
- [x] 敵人數量 1.5 倍：存活上限 6／9／15／21／27（0／60／150／240／300 秒錨點線性插值）；特殊型場上沒有下一隻就是，同時恰好 1 隻，開局第一隻即特殊型。血量 350、速度下限 480cm/s。
- [x] 敵人卡邊界／柵欄淨位移 watchdog 傳送回場內；友軍卡 House 根治（watchdog 無 leader／attack 門檻、seek 高度門檻、free-capsule recovery）。
- [x] 觀察者手骨尺寸還原使用者判「很棒」的原設計（0.70／0.40 螢幕高）；先前校準放大版已還原。
- [x] 結算優化（30fps cap、ScreenPercentage 30、霧格粗化、ViewDistance 0.35、陰影 256、敵人／物品隱藏凍結）與最小化打包腳本一併 push；本里程碑重新打包逐類驗證。
- 清理：已 merge worktree 全清；`jump-hud`／`special-buff` 平行重複施工丟棄（主線版已含 LEAP HUD 與特殊型強化數值）。
- 未驗：朋友搜房（新包）、真雙機、Hotel 2 樓寶箱可見、爆炸音效聽感、27 隻上限 Low preset 幀率。

## 2027-01-01 里程碑：手榴彈＋三彈種全 merge 主線

- [x] 手榴彈：每人獨立 2 顆、按 G 沿準心噴出（省投擲動作）、真實計時引信 2.0 秒空中可爆、半徑 450cm 友傷、爆炸音效自製、HUD 右下精簡圖示化（手榴彈圖示＋存量點＋G｜彈匣）。使用者 PIE 確認 OK。
- [x] 三彈種：霰彈（扣 1 發 8 顆×14、彈匣 4）、三連發（3×35、彈匣 24）、全自動（n 連發至空匣、16 傷、彈匣 16）；寶箱掉落專用拾取物抽換、舊武器掉落成物品、備彈無限彈匣需換彈、模型未換。使用者 PIE 確認 OK。研究見 `WEAPON_FIRE_MODES_RESEARCH_2026-12-31.md`。
- [x] 掉槍寶箱三處：Hotel 2 樓房間、後院馬廄、水塔下（150hp 三槍破）。Hotel 2 樓抓圖未親眼驗證。
- [x] 飛行敵人：水平命中膠囊修準心射擊、高空不吃地面物品（Z 差 ≤60cm）；廁所小屋 anchored 堅固可破壞 600hp 推不動；友軍卡死室內 watchdog 傳送回隊伍。
- [x] 觀察者手骨 HUD（掌心朝螢幕中心、半屏高、圖層 HUD 之下）、玩家死亡捂腹倒地鏡頭漸遠、子彈微光、死後不標示——2026-12-31 已 merge，本次一併 push。
- 優先序調整：換彈匣動畫／蹲下等高模角色再套，往後放；debuff 四提案已被觀察者介入解決／反效果，不施工。
- 未驗：朋友搜房（新包）、真雙機、Hotel 2 樓寶箱可見、爆炸音效聽感。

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
- [x] 觀察者模式範圍限制（2026-12-27 施工）：位置夾 X±2700/Y[-1900,2500]、最低 Z=150（地面上50）、天花板 Z=2100（地面上20m、Hotel屋頂上約7m）；夾軸清向外速度防抖。
- [x] 多人連線頁面美工（2026-12-27 施工）：排行榜式欄位表（房間/房主/人數/ping/關鍵字）、交替列、hover金光、哥德金字深色底、代碼區層級、空列表提示；IP進階預設隱藏。
- [~] 多人頁面分組改版（2026-12-27 使用者分組，worktree `mp-menu-grouping` 平行施工）：左開房組（房間名稱/開房/房間代碼文字）、右加入組（搜尋房間/代碼輸入/代碼加入/下方列表），小標題+分隔線分區；關鍵字為背景比對標記，輸入框收進開發者進階（與IP同區預設隱藏、預設Nightmare不變）。待 merge 回主線後 build/抓圖驗證。
- [x] 敵人吃 debuff 疊加原型（2026-12-27 使用者核准規格）：地面 Walk 敵人偵測 950cm 內室外 debuff（紅標分類：血量<0／速度<1／跳躍重力有效比<1，含死區）、65% 機率改道撿（決策間隔 1.5s、吃後冷卻 4s、室內不撿防卡牆）；上限 5 層滿層停吃，每層攻擊 +8、速度 ×1.025（5 層 ×1.131、最快 520→約 588 追不上玩家 600）、體型 ×1.08（5 層 1.47 倍碰撞同步放大）、血量不疊；全身血紅 emissive 隨層數（材質、無逐隻點光源）；疊層打中玩家附加減速 ×0.7／2s 連鎖、無疊層不附加；host 權威、層數複製同步體型發光。PIE 體感與狂潮連鎖待驗。
- [x] 敵人仇恨/分離/成長加強（2026-12-28 使用者定案）：玩家 1600cm 內有視線（或 800cm 內）放棄 debuff 改道與遊蕩直追，吃完立刻鎖定最近玩家；敵人間分離推力（240cm 半徑）擠角落散開，配合 unstuck；成長加強 Walk 5 層每層攻擊 +10、速度 ×1.04（最快 520→約 633，剛好比玩家 600 快）、體型 ×1.08；Hover 上限 3→4 層（最快約 608）。Acceptance 52/52（aggro abandon、separation spread 157→537）。PIE 威脅感待驗。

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
| `MVP_ACHIEVEMENTS_2026-12-28.md` | MVP 成果整理 | 2026-12-28 交付，場景/物件/玩家/敵軍/多人/UI/驗收 |
| `COFFIN_DESTRUCTIBLE_2026-12-30.md` | 棺材破壞 | 已 merge 主線 |
| `DESTRUCTIBLE_OBJECTS_2026-12-30.md` | 可破壞物件清單位置分級 | 已 merge 主線 |
| `ART_PREPRODUCTION_TRACKING.txt`/`HUD_REDESIGN_BRIEF.md` | 美術/HUD 追蹤 | 基準仍有效 |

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
- [x] 壓回 1GB 已完成（2026-12-27，**新基準 627.5MB／29 檔，0.613 GiB**，ucas 430.2MB、exe 159.1MB）：IoStore 實查發現 ucas 中 Engine Plugins 佔 879.7MB（MetaHuman 776.7、NNE 98.4），遊戲本體 Content 僅 306.8MB；先前估「停 plugin 省 34MB」只算 DLL、嚴重低估。7z 再壓只到 1.36GB 是因內容已 Oodle/BC/Vorbis 壓縮，空間在移除未用內容不在再壓。
- 停用清單（`Nightmare.uproject` 改 `Enabled: false`，可逆）：`MetaHumanCharacter`（連帶 MetaHumanAnimator/CoreTechLib AlwaysCook 內容消失）、`NNEDenoiser`、`NNERuntimeORT`（連帶 DirectML/ONNX DLL 不進包）。開回方式：改回 `true` 後重跑 `package_cap_and_label.py` 重建 PAL；停用期間 Editor 開不了 `SurvivorPrototype`（資產未刪，MetaHuman 本就放很後面）。
- 保留不動：`Interchange`（僅 2.8MB，角色材質有引用其函數，停用有材質損壞風險）；SM5 shader（舊顯卡 fallback，移除有相容影響，只省約 11MB 不值得）；ControlRig 等小 plugin（合計約 1.7MB，部分是依賴）。貼圖 cap 512 不需要為 1 GiB 做。
- 無影響驗證：MetaHuman/NNE 清單歸零，遊戲資產 306.8MB 不變（WesterTown 714、OldWest 241、Audio/UI/Decals/音樂在包，件數差 1 為排除的 SurvivorPrototype），字型 4 支在包；Build 成功、Tests 213/214（既知 Music 音量項）、Acceptance 38/38、打包版 `-nullrhi` 25 秒未退出；使用者確認後授權 commit+push。
- 過程中分類件數驗收攔下兩事故並已防護：(1) plugin 變更使 asset registry 快取失效，PAL 重建被截斷成 46 件（原 893）導致 WesterTown/OldWest 歸零——`package_cap_and_label.py` 改先同步掃描 `/Game`，載入率低於 90% 拒絕存檔，closure audit 排除 MetaHuman 目錄；(2) UAT archive 不刪舊檔，DirectML/ONNX DLL 殘留——`package_minimal.ps1` 改打包前先清 archive 的 Windows 目錄。
- 注意：`Content/Map/PAL_NightmareCook.uasset` 只在 agent clone，二進位未隨 snapshot push；fresh clone 需重跑 `package_cap_and_label.py` 重建 label，或另行補推。Fab 資產與字型二進位不進公開 repo。
- 玩家越界回收（2026-12-26 使用者回報：吃超級跳躍一跳出地圖回不來，隊友已有回收、玩家沒有）：玩家 Tick 追蹤界內落地安全位置（邊界內縮 120cm、空中不記錄），越界（X±2700、Y[-1900,2500] 外）或墜落地面下 300cm 時傳送回最後安全落地點（無紀錄回出生點）、地面吸附、清速度、2 秒冷卻；不改超級跳躍倍率。Log `PLAYER_RECOVERY`；抓圖序列 `NIGHTMARE_CAPTURE_PLAYER_RECOVERY=1`（界外→回收界內）；單元測試 `Nightmare.PlayerBounds`。

## 9. 2026-12-27 浮空爐具修復＋下一步計畫（使用者定案）

- 浮空爐具：`SM_Stove_01a`（96x122x145）原在 (1650,950,GroundZ+120)，位於 CommonHouse 門平面（doorXY x=1479）以東、東牆外，卻用室內地板高度，懸空 120cm 在後院側門口外。修復先移入 House 室內東北角 (1320,980) 落地；2026-12-27 PIE 使用者判排煙管面對室內、沒靠牆不合常理。盤點 House 四牆：北牆窗／內建書櫃／窗、東牆窗／門／窗、南牆門+窗、西牆樓梯隔間，無實心外牆段可放，故爐移 Hotel 大廳東牆實心段（吧台南側、窗與吧台櫃之間，(-335,300)，yaw 90 管朝東入牆、爐門朝大廳）。抓圖見 `captures/stove_fix/`（舊）與 `captures/stove_hotel/`（新，含標註側角圖）。
- [x] 下一步 1（夜間批次 A，2026-12-27 凌晨完成、本機 commit 未 push，等 PIE）：血量 1/5＋死後觀察者。
  - 數值取捨：倖存者血池 `MaxStamina` 1000→**200**（玩家與 NPC 隊友共用同一 component，一併 200）；基礎消耗 5→**1/s** 等比縮放，回合曲線 300 秒總消耗約 165/200，時鐘壓力比例不變、乾淨跑完不會被消耗本身耗死。敵人攻擊 5–20、回復物品 ≤30 維持絕對值：每擊 2.5–10% 血池（變脆、非一碰死；滿血約吃 10–40 擊才死，不計消耗），回復約 15% 血池變得有感。子彈傷害與血池脫鉤維持 **50**（原公式 MaxStamina/20 會變 10、敵人血量帶 50–700 未變，等於 TTK 五倍；隊友子彈本來就絕對值 50）。敵人血量帶不變。
  - 觀察者：結算判定改以「隊友＝人類＋NPC」為單位（原單人＋NPC 時玩家一死直接結算，不看 NPC）。玩家死→切觀察者（出生在最近存活隊友上方俯視隊友）、HUD 頂部常駐「觀察者模式／隊友存活 N · 剩餘 m:ss」。**觀察者設計（使用者 2026-12-27 PIE 定案，CS 式）**：W 沿相機視線方向飛（含 pitch，抬頭上升、低頭下降）、S 反向、A/D 橫移、滑鼠轉向，不加 Space/Ctrl 升降鍵，HUD 不放 WASD 說明（熟悉操作）。夜間初版相機未跟隨控制旋轉（視角卡死亡方向）已修：`Camera->bUsePawnControlRotation=true`；acceptance 轉向 90°＋抬頭後 W 位移含 Z 上升驗證（dz=+266、dotNew=1.00）。**觀察者 HUD 參與度（2026-12-27 PIE）**：只關自己血條/物品區/彈匣/準星，隊友血條列（含真人隊友）、回合時鐘/階段、隊友物品 toast、階段公告全部維持（Controller 持有 spectator status HUD，companion toast 在領隊死亡時改投觀察者 HUD）；抓圖 `captures/spectator_hud2/`。隊友全滅→失敗結算；任一隊友撐到 300 秒→勝利結算（玩家在觀察中也算贏）。最後一名隊友在 300.0 秒同 tick 死仍判負。隊友 Leader 只認存活倖存者 pawn，觀察者不會牽引隊友。單人無隊友死即結算不變。
  - 驗證：Build 成功、Tests 213/214（既知 Music 音量項）、Acceptance **39/39**（三路徑：玩家死觀察不結算＋HUD 可見／殺隊友全滅結算／觀察中隊友撐到 300 勝利結算）；抓圖 `captures/batchA_spectator/`（存活 HUD 體力 200/200、觀察者 HUD＋隊友入鏡，NoFog＋capture-only 燈/凍結隊友）。真人 PIE 手感（變脆程度、觀察飛行）未驗。
  - **測試參數（2026-12-27，使用者）**：他只測到自己刻意死亡，隊友都存活測不到全滅結算。只改單一參數點 `NightmareStaminaComponent.cpp` 基礎消耗 1→**5/s**（×5），倍率曲線／敵人攻擊／物品／子彈傷害全不動。整局消耗積分 165.3×5=**826.5**（血池 200），無回復/受擊下約 **104 秒**被時鐘耗死，玩家與隊友皆然，可測觀察者等隊友全滅結算。**已回復（2026-12-27 PIE OK 後）：基礎消耗改回 1.0f，`NightmareStamina.spec.cpp` default drain 斷言同步改回 1.0。**血量 200 這組保留定案。
- [x] 下一步 2（夜間批次 B，2026-12-27 凌晨完成 code 端、本機 commit 未 push，等 PIE）：多人連線同步補齊。細節見 `docs/MULTIPLAYER_STEAM.md` 檔頭「2026-12-27 批次 B」。
  - 盤點：Steam AppId 480 session／SteamSockets／找房 UI／host 權威 flow／觀察者先前已存在；缺口在背包未複製、撿取/使用/換彈無 Server RPC、pickup/敵人/隊友/crate 欄位未複製、client 本機重複 spawn 物理 prop、中途加入生成、lobby 人數不可見。
  - 補齊：背包 slot 狀態複製（OnRep 重建）、撿取/使用/換彈/翻滾 Server RPC＋toast/音效 Client RPC、彈匣與速度/跳躍/重力效果複製（client 套 movement 參數防 rubber-band）、pickup def/已撿/凍結複製＋touch 只在 host、敵人 stats/血量/凍結複製＋受擊 multicast、隊友 slot/凍結複製＋撿物提示 multicast、crate 初始狀態複製＋client 本機重複副本自刪＋破壞 multicast、lobby 真人數複製＋主選單等待狀態、中途加入安全生成（選單/結算期不生倖存者）、回主選單保留 session 當 lobby（決策待 PIE 確認）、IP 直連 fallback（僅 Steam 未運行/`-nosteam` 時可用，Steam 房仍主路線）、remote pawn HUD widget 每 tick 錯誤修復。
  - 驗證：Build 成功、Tests **216/217**（既知 Music 音量項；新增背包鏡像/彈匣/效果 3 項）、Acceptance **39/39**（單人+NPC 不退步）、本機雙實例（同 PC 兩程序 listen+client 連 127.0.0.1、`-nosteam` IpNetDriver）`Scripts/run_net_dual.ps1` **25/25 PASS**（join/生成/隊伍上限 4/物品敵人 crate 數一致 48=48/撿取使用 touch RPC/翻滾視覺/換彈/敵人血量/crate 破壞同步/client 離開補 NPC）。
  - 待驗（需使用者/朋友）：真雙機 Steam AppId 480 建房/搜房/加入/relay、正式 AppId 與商店、Overlay 邀請、host 斷線/踢人/超時、打包版雙機、真 1080p 多人手感 PIE。

## 2026-12-30 觀察者判定（已處理）
- [x] 三標示 HUD（左 GRAB/右 POSSESS/中下 BREAK）可互動亮起、互動震動；看著誰打誰優先級、高度寬容判定、冷卻不鎖打擊。

## 玩法擴充記錄（2026-12-30，先記錄不要開工）
- [x] 人物動畫增加死亡倒地，倒地過程鎖住鏡頭漸遠，再進入觀察者模式（2026-12-31 已 merge 主線，等 PIE 判手感）。GASP 與 MC Sample 皆無 death clip（盤點明載）；用最接近的現成 MC `am_InjuredBelly_DropToFloor`（5.5s，pelvis 89→15cm、head 147→14cm，捂腹沉到地板俯臥）retarget 到 survivor（`Scripts/retarget_mc_death_clips.py`，輸出 gitignored `Content/Art/Characters/MCDeathRetargeted/`）。Fight Knockdown/Kickdown B 受害者全程站立（pelvis ~94cm 不倒）不可用；Stand→ProneCrawl 是主動趴下爬行，讀感不對。玩家本體死亡：2.2s 倒地 scrub＋鏡頭鎖 yaw、pitch 緩到 -32°、臂長 400→760cm 漸遠，2.8s 後切觀察者、屍體留場（開局/重開/回選單清除）。附身友軍身體死亡不套用（`TickPossessedBodies` 直回觀察者，EliminatePlayer/BeginDeathFall 雙守衛）；附身敵人是 SpectatorPawn 驅動 EnemyActor，不經此路徑。
- [x] 射擊中心與路線：槍管 pitch 跟隨準星 ±38°。
- [x] HUD 狀態全路徑修復（含附身敵人被擊倒清空體力/層數、三標示恢復）。


## 10. 2026-12-28~31 里程碑（push 前整理）
- [x] 敵人吃 debuff 疊層（Walk 5/Hover 4、攻擊+10/速度×1.04/體型×1.08 每層）、仇恨玩家優先、分離、環場路線、Low preset 發光可見、卡住脫困。
- [x] 多人：房間列表/代碼加入/複製代碼、ESC 選單正規離開、steam_appid 打包修復（Shipping 缺 txt 為搜不到房根因候選，待朋友重測）、Development 診斷包（Shipping 無 log）。
- [x] 觀察者介入：抓取定身（活人2s/上限5s、冷卻差異化）、揍物品3下、行為計分、附身敵軍（朝滑鼠方向飛、玩家血紅標記、淡血紅 vignette）、附身友軍完全等同玩家（只顯示「控制中」）、友軍跟隊/卡住傳送/穿牆標記、三標示 HUD 內移。
- [x] 可破壞物件：木箱/木桶/棺材/寶箱（掉 loot）/椅子/扶手椅/撲克桌/餐桌/後院長椅，同一 ANightmareDestructibleCrate 類參數分級。牛車 450kg 重物級。
- [x] 血量200定案、物品池40/開局12、UI版面定案。
- [x] 2026-12-31 晚間全 merge：觀察者手骨 HUD（拆方塊框架、整隻手半屏高、掌心朝螢幕中心左右相對、靠外側底緣不畫前臂、高亮做在手上、打物品雙拳琥珀、BREAK 只留文字計數）、玩家死亡倒地（捂腹 IK 修手臂反折、鏡頭鎖定漸遠、屍體留場、附身死亡不套用）、子彈自體微光（琥珀亮芯+光暈、Low 可見、修子彈原本不渲染）、死後標記修復（觀察者/附身敵人標記只標存活玩家與 NPC，死亡/倒地/屍體不標；附身友軍身體仍標）。
- [x] 槍械模式研究（只研究未施工）：`docs/WEAPON_FIRE_MODES_RESEARCH_2026-12-31.md`——全自動=n 連發間距縮短打到彈匣空、每發扣彈獨立命中；霰彈扣 1 發多顆；彈道變化預留散佈/後座/下墜三介面；順序 n 連發→全自動換參數→霰彈→彈道逐項。
- 驗證基準：Tests 唯一失敗既知 Music 音量項；Acceptance 95~96/96（各批），全 merge 後里程碑全套重驗。
- 待辦：朋友重測搜房（重包 Development zip）、真雙機同步、換彈夾/蹲下動畫、死亡倒地/手骨/子彈微光 PIE 判讀、路障原型、debuff四提案、裝飾木桶一致化/牛車破壞、正式AppId、LFS補推、Restore-AgentSsh實跑、握拳 sprite 偏爪狀待改善。
- 排除公開repo：PAL二進位、Fab素材、captures/、子集字型（fresh clone重跑 package_cap_and_label.py 重建PAL、重建字型子集）。
