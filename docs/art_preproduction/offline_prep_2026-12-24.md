# 離線準備（2026-12-24 晚間，使用者中斷網路數小時）

範圍：只做本機文件／腳本／程式碼對照。**未連 PC、未跑 UE、未驗證任何新資產**；
下列放置座標與 clip 名稱皆為「回線後執行清單」，不是已完成宣稱。未 commit/push。

已知前提（來自先前實查與使用者回報）：
- Dekogon 只有 VOL1/VOL5/VOL6 + Shared 在 agent clone（871 檔/9.61GB），VOL2–4 不在專案，使用者已確認先 1/5/6。
- MC Sample 246 檔/159MB、126 支動畫，骨骼 MCUE5v2（UE5 Mannequin 系）。
- Dirt & Grime 與 Megascans 血跡三件已搬到 `D:\DDD\agent\FabLibrary`：
  `20 Free Dirt & Grime Decals-6a16a914`（UE 專案，Content/DirtGrimeFree，20 instances）、
  Blood Stain sg3bdgoc、Hand Smear se0wefxp、High Velocity Blood Spatter sfjjcfzp（皆 2K Texture Set）。
- MetaHuman Joints Only rig 已完成，assembly 因記憶體不足延後；人物先延後。

---

## 1. Dekogon VOL1/5/6 精選放置計畫

原則（沿用 dekogon_mc_inventory.md）：無後綴 mesh 為主、`_NN_` 只給近景主角 1–2 件；
貼圖 MaxTextureSize cap 1024（近景 2048）；demo maps 不進 cook；不改碰撞/玩法/spawn/nav，
陳設不得擋門、樓梯、物品生成點與 NPC 路徑；每件放置後抓圖校兩輪才算數。
執行方式比照既有場景：runtime 由 NightmareArtSubsystem 以 LoadObject 路徑載入並 Spawn，
缺檔降級不生成（fresh clone 無 Fab 資產仍可跑），路徑常數集中一處方便審計引用。

### Hotel 室內（VOL1 主力 + VOL5/6 點綴）
| 物件 | 來源 | 位置意圖 | 備註 |
|---|---|---|---|
| Bed_01/02（無後綴） | VOL1 | 客房 2–3 張，靠牆 | 床單色偏亮時以材質 tint 壓暗 |
| Dresser / Cabinet | VOL1 | 客房/走廊 | 勿擋門扇開啟弧 |
| WallShelf | VOL1 | 客房、儲藏角 | 高度避開角色頭部視線 |
| Table_Small + Chair | VOL1/VOL5 | 客房/大廳 | 桌上可放 Candles |
| Desk + Office_Cabinet | VOL1 | 大廳櫃台後 | 旅店清冊敘事，配 Job_Board |
| Sink | VOL1 | 後場/盥洗角 | 配 grime decal |
| Piano（無後綴 0.2MB，禁用 NN 58MB） | VOL6 | 大廳主角 | MC Piano play clip 之後可對位 |
| Candles ×3 組 | VOL6 | 大廳/客房桌上 | 只作視覺，不新增動態光（效能） |
| Wall_Deer_Mount | VOL6 | 大廳牆面 | 哥德狩獵敘事 |
| Job_Board | VOL6 | 大廳入口牆 | 公告板敘事 |
| Curtains | VOL5 | Hotel 窗 | 選深色款，避開窗光爆白 |
| Rugs | VOL5 | 大廳/走廊 | 壓住地面 pale disc 的視覺替代 |
| Armchair / Pokertable / Stove / Chest | VOL5 | 大廳/公共區 | Chest 只作視覺，不偷渡搜刮玩法 |

### CommonHouse（VOL1/VOL5）
- Bed、Table、Chair、Shelf、Stove、Chest、Rug 各 1–2 件，與 Hotel 區分密度（較生活化、較少哥德）。
- 室內燈池已存在（第 1 批），陳設避開燈池正下方爆白點。

### 後院（VOL5/VOL6）
- Outhouse（無後綴 0.5MB）後院角落主角；Barrels、Crate 沿圍欄分組；Bench 靠牆；
  Farm_Tool、Toolbox、Saw_Blades 靠馬廄棚/木柴堆；Lighting_Outdoor 只作模型不加光。
- 避開菜園、井、晾衣與既有 decal 腳印路線。

### 街道/門廊（VOL5/VOL6）
- Barrels/Crate/Bench 分散門廊與街邊（維持掩體感但不改碰撞契約前先確認現有碰撞）；
  Shutters 補 Hotel/CommonHouse 窗；Flag（破損）掛 Hotel 門廊；Chimney_Set 只在屋頂遠景需要時。
- 街道中央保持空曠（敵人路線與空投可讀性）。

### 體積守門
- 精選目標：引用 mesh ≤ 40 件、貼圖 cap 後 OldWest 進包量以引用審計為準（目標 < 300MB）。
- 施工批同時跑 cook 引用審計，確認 demo maps、未用貼圖、StonePineForest 未被拉入。

## 2. MC Sample retarget 短名單（約 20 支）

Retarget 路線比照 GASP 第 3 批：有界複製 .uasset 保 package path + rename_directory，
**禁用 migrate_packages**（曾遞移拉入 974 檔）。來源骨骼 MCUE5v2 → 現行 Human_Skeleton；
若之後換 MetaHuman，本批 retarget 成品為拋棄式、整合結構可沿用。成品 gitignored 只留 agent clone。
整合一律 null fallback；不偷渡特殊感染者/攻擊型態等未定玩法，只先備 clip 與 preview。

| # | Clip 組 | 用途 | 優先 |
|---|---|---|---|
| 1–3 | InjuredBelly idle ×3 | 感染者/倖存者低體力 idle 變體 | 高 |
| 4–5 | Injured turn 90/180 | 受傷轉身 | 中 |
| 6–8 | Injured walk fwd（NoRM/start/stop） | 感染者蹣跚步態 | 高 |
| 9–10 | Injured drop to floor / get up | 倒地/起身（death 缺口部分替代） | 高 |
| 11 | Injured loop（倒地） | 倒地狀態 | 中 |
| 12–13 | UndeadFours Eat 01/02 | Hover/四肢進食姿態候選 | 高 |
| 14–15 | Undead transitions ×2 | 四肢↔站立轉換 | 中 |
| 16–18 | ProneCrawl start/stop/transition | 倒地爬行 | 中 |
| 19 | Drunk walk NoRM | 感染者不穩步態變體 | 中 |
| 20 | Swagger walk NoRM | 步態變體（節制使用，勿喜劇化） | 低 |
| 備選 | Idle look around / scratch arm、Piano play、Moonshine drink | NPC 生活感、Hotel 鋼琴對位 | 低 |
| 不採用 | Dance/Sing/Propose/PretendHorse | 與恐怖基調不合 | — |
| 列管 | Fight knockdown/kickdown | 攻擊型態未定，先不接 gameplay | — |

缺口不變：無 reload、pickup/use、hit reaction 專用、death 專用 clip。
每支量測 root travel 速度（比照 GASP probe），in-place 播放、CMC 擁有位移。

## 3. Dirt & Megascans decal 匯入/放置

**腳本已在本機備好**（離線前已寫入工作副本，是否已在 agent 執行待回線核對 log）：
- `Scripts/run_fablibrary_import.ps1`：whoami、Editor 未開檢查、有界 robocopy DirtGrimeFree
  的 Instances/Materials/Textures（不帶 Maps/Showcase）到 `Content/DirtGrimeFree/`，
  跑 headless import、grep 材質編譯錯誤、列出產出、git check-ignore 驗證。
- `Scripts/import_fablibrary_decals.py`：Megascans 三組 Texture Set 匯入
  `/Game/Art/Decals/Megascans/`（BaseColor sRGB、Opacity/Roughness grayscale、Normal normalmap，
  MaxTextureSize 2048），建 deferred decal 材質 M_MegaBloodStain/HandSmear/BloodSpatter，
  OpacityScale 預設 0.85/0.80/0.75（掃描血跡偏強，先克制）；Dirt 貼圖 cap 2048 並匯出 BC 縮圖供辨識 family。
- `.gitignore` 本機已含 `Content/OldWest/`、`Content/MC_Sample/`、`Content/DirtGrimeFree/`、
  `Content/Art/Decals/Megascans/`（回線後須確認 agent clone 同步到同一版並 check-ignore 通過）。

放置計畫（與第 4 批自製 decal 互補，不重疊堆疊；SortOrder 高於自製層）：
- BloodSpatter：Hotel/CommonHouse 門內側牆、走廊轉角（高速噴濺敘事），每處 1 個、尺寸 120–180cm。
- HandSmear：門邊/門框旁牆面、樓梯扶手牆，高度約 110–140cm，方向朝門把。
- BloodStain：門檻與室內地板，接既有拖痕/腳印路線末端。
- Dirt/Grime：牆角、門檻、Stove/Sink 周邊、燭台上方燻痕；先看 BC 縮圖辨識 F01–F10 family 再選，
  不整包 20 個全放，精選 8–12 個。
- 驗證：build/tests/acceptance、固定視角抓圖校兩輪（太強/太卡通就降 OpacityScale 或尺寸）、
  log 確認 placed/missing 數、材質編譯無錯誤。

## 4. HUD/場景/角色 程式—文件一致性檢查（本機靜態對照）

一致（程式與文件相符）：
- HUD C 淡出：`HudTargetOpacity` 平靜 0.80、緊急 1.0；`IsHudUrgent` 條件為體力 ≤35%、
  換彈/彈匣 ≤2、敵人 ≥6、隊友歸零或體力 ≤25%，與 tracking 第 2 批記載一致；時鐘下限 0.88 在 widget 層。
- HUD 預留格「留」、BloodMoon 模式、隊友列、彈匣刻度皆在程式中，A+B+C 記載屬實。
- 角色 GASP：SVA 八方向 walk/run + idle/crouch idle/fall/land 路徑、30° hysteresis、
  play rate clamp 0.55–1.8、16 支 gait 全載入才啟用（bGaspAvailable）、缺檔 fallback 舊 clip，
  與第 3 批記載一致。
- 物品：標籤 WorldSize 15、1700cm 外隱藏、光環 decal 115cm、M_DecalItemRing 路徑，
  與第 4 批記載一致。
- 霧：density 0.50、StartDistance 250cm，程式註解明示待 PIE 判讀，與文件一致（定案 0 尚未改）。

不一致/過時（文件需修正，已在 tracking 末節補註）：
1. `dekogon_mc_inventory.md` 與 tracking 晚間盤點節仍寫「gitignore 未涵蓋 OldWest/MC_Sample」、
   「Dirt 不在專案」——本機 .gitignore 已補四行、Dirt 已在 FabLibrary 待有界複製；agent 端同步待回線確認。
2. tracking 第二節 GASP「尚待建立專案」、Dekogon/MC/Dirt「尚未下載」、MetaHuman「待啟用」
   等早期狀態已被後續進度取代，閱讀時以末節進度為準（文件本身未逐段改寫，避免離線大改）。
3. `PROGRESS_AND_BACKLOG.md` §3 仍列「橫移 strafe 動畫 clip（目前前進 clip 橫移）」——
   第 3 批 GASP 八方向已接手（agent 本地資產），此項應改為待 PIE 手感判讀。
4. PROGRESS 霧條目寫 StartDistance 定案 0，實際程式 250cm；文件他處已註明待判讀，PIE 拍板後統一。
5. MetaHuman：tracking 早期節寫 auto-rig 待授權，實際 Joints Only rig 已完成、assembly 因記憶體延後。

未查（需回線）：agent clone 與本機 repo 的實際差異、decal import 是否已執行、
OldWest/MC 資產引用、cooked 體積、真 1080p 幀時間。

## 5. PIE 判讀清單（使用者回來後一次整批）

場景（第 1 批）：霧 StartDistance 250 vs 回 0；整體亮度/飽和；HOTEL 招牌是否過曝；
草皮 pale disc；室內燈池漏光；後院/街道觀感。
HUD/選單/結算（第 2 批）：真 1080p 可讀性；淡出 0.80 體感；血月圓章；選單天際線存在感；結算封印。
角色（第 3 批）：八方向移動手感/foot sliding（尤其 strafe/backpedal run）；sector 切換 pop；
idle 重心與瞄準上半身僵硬；fall/land 時機；翻滾/換彈節奏（既有）。
Decal/物品（第 4 批）：自製血跡是否太淡；外牆滴流/手印可讀性；物品光環脈動；標籤 17m 隱藏是否影響找物。
玩法既有：物品密度（上限 40/開局 12）；狂潮階段界線感；NPC 生存率。

## 6. 回線後施工順序（建議）

1. 先核對 SSH host key 再連線：2026-12-24 盤點時 `~/.ssh/known_hosts` 驗證失敗（與既有 hashed entry 不符），當次改用 accept-new 寫入暫存檔後 whoami 正確；host key 是否真的換過、或只是連線主機名稱/IP 不同，尚未核對。助理端既有 ED25519 指紋為 `SHA256:0BplfQwFwT6BDo7T5fFQrtKqhZmlVe3egZ+m2mSWE4E`；回線後先請使用者在 PC 本機比對 `C:\ProgramData\ssh\ssh_host_ed25519_key.pub` 指紋，相符才更新 known_hosts 並繼續，不符先停下查因、不 sync。之後 whoami + Editor 狀態 + agent/本機 git 狀態核對；確認 decal import 腳本是否已跑、log 與產出。
2. 使用者 PIE 整批判讀（§5）→ 依判讀修霧/亮度/HUD/動畫參數。
3. Dekogon 精選陳設批（§1）+ 貼圖 cap + 引用審計 + 抓圖兩輪。
4. Dirt/Megascans decal 放置批（§3，若 import 未完成先跑腳本）。
5. MC retarget 批（§2 先高優先 10 支）+ preview 抓圖，不接未定玩法。
6. 效能/打包審計：StonePineForest/OldWest 引用、武器 Nanite usage flag、真 1080p 幀時間。
7. MetaHuman assembly 待設備/記憶體；repo 同步策略定案後才 commit，PIE 確認後才 push。
