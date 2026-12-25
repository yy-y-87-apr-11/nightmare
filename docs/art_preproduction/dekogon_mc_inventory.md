# Dekogon Old West / MC Sample 盤點（2026-12-24 晚間）

唯讀盤點 agent clone `D:\DDD\agent\nightmare\Content`（SSH `whoami` = `laptop-1kvutb9r\nightmare-agent`）。
未修改/移動/刪除任何資產，未 commit/push。

## 結論先講

- **Dekogon 只進來 VOL1 / VOL5 / VOL6 + Shared**，VOL2–4 不在專案裡（871 檔、9.61GB）。
  VOL1=室內家具、VOL5=小鎮道具、VOL6=小鎮+工業——剛好是最需要的三包，但 9.61GB 幾乎全是貼圖與 Nanite mesh。
- **MC Sample 完整進來**（246 檔、159MB）：126 支動畫 + Demo 角色/物件/關卡。
- **Dirt & Grime Decals 不在專案裡**：Content 下無 Dirt/Grime/Decal 資料夾（只有自製 `Art/Decals` 與 WesterTown 舊貼圖）；
  今晚 18:00 後新增檔案只有 OldWest 871 + MC_Sample 246 + Art 1。decal 包可能只加到收藏庫、還沒「加入專案」，
  或加到別的專案。需使用者在 Launcher 對 Nightmare 再按一次加入。
- ⚠️ **gitignore 未涵蓋**：`Content/OldWest/` 與 `Content/MC_Sample/` 目前是 untracked（`??`），
  `.gitignore` 只有 WesterTown/StonePineForest/sA_Megapack_v1/GASPPrototype。
  Fab 原始檔不可進公開 repo——**下次 commit 前必須先補這兩行 ignore**，否則 `git add .` 會把 9.8GB 推上去。
- Content 總量已達 **3,429 檔 / 14.99GB**（OldWest 9.61 + StonePineForest 3.06 + WesterTown 1.20 + 其他）。
  打包前必須做引用審計：只 cook 被引用資產，demo map 與未用貼圖不可進包。

## OldWest 結構

| 資料夾 | 檔數 | 大小 | 內容 |
|---|---:|---:|---|
| VOL1 | 259 | 3,062MB | Meshes 88（163MB）、Textures 121（2,880MB）、Materials 41、BP 3、Maps 6 |
| VOL5 | 267 | 3,690MB | Meshes 68（296MB）、Textures 148（3,377MB）、Materials 45、Maps 6 |
| VOL6 | 311 | 3,084MB | Meshes 146（784MB）、Textures 122（2,291MB）、Materials 38、Maps 5 |
| Shared | 34 | 5.8MB | master materials、impostor/grass-wind 函式、glass、LUT/noise 貼圖、backdrop mesh |

- Demo maps：每包 `Demonstration` / `Demonstration_NN` / `Overview`（各 0.1–0.3MB，引用全包資產，**不可進 cooked 包**）。
- 貼圖是體積主因：391 張共約 8.55GB，單張多為 15–42MB（推測 4K BC7 + mip 全存），
  VOL1 有 30 張 >30MB、VOL5 有 32 張 >30MB。檔名無解析度標記（僅 2 個含 1K）。
- Mesh 分兩種：無後綴版 0.1–0.9MB（一般 LOD mesh），`_NN_` 版 1–80MB（推測 Nanite 高模）。
  最大檔案：`SM_Door_NN_06c` 80MB、`SM_Piano_NN_01a` 58MB、`SM_Shutter_Set_NN_02a/e` 各 53MB、
  `SM_Toolbox_NN_01a` 48MB、`SM_Door_NN_06a` 46MB、`SM_Chair_NN_05a` 44MB、`SM_Chest_NN_05c` 42MB。
  **精選原則：優先用無後綴版，`_NN_` 只給近景主角道具 1–2 件；貼圖進包前 cap 到 1K–2K。**

### VOL1 室內家具（Hotel / CommonHouse 主力）
Bed×24（含 NN）、Desk×28、Dresser×6、Cabinet×5、OfficeCabinet×6、Sink×8、Table×4、WallShelf×4、WorkTable×2。
→ Hotel 客房：Bed_01/02、Dresser、WallShelf、Table_Small、Sink；大廳/辦公：Desk、Office_Cabinet、Cabinet。
  全部取無後綴版即可，單件 <1.7MB。

### VOL5 小鎮道具（街道 / 後院 / 室內點綴）
Armchair、Barrels×3、Bench、Chair×2、Chest×3、Crate×3、Curtains×12、Outhouse、Pokertable、Rug/Rugs、Stove×2。
→ 街道/後院：Barrels、Crate、Bench、Outhouse（後院主角，取無後綴 0.5MB 版）；
  Hotel 室內：Curtains（窗）、Rugs、Armchair、Pokertable、Stove、Chest（可當搜刮/互動視覺）。

### VOL6 小鎮+工業（場景敘事）
Candles×3、Chimney_Set×8、Door×8+Double×8、Farm_Tool×4、Flag、Gear_Set×9、Job_Board、
Lighting_Outdoor×2、Piano、Saw_Blades×3、Shelf、Shutter_Set/Shutters、Toolbox×17、Wall_Deer_Mount×2。
→ Hotel：Piano（大廳主角，NN 版 58MB 太重，取無後綴 0.2MB）、Candles、Wall_Deer_Mount、Shelf、Job_Board（公告板敘事）；
  後院/街道：Farm_Tool、Toolbox、Saw_Blades、Lighting_Outdoor、Shutters、Chimney_Set、Flag（破損旗，哥德氛圍）。

## MC Sample 結構

| 資料夾 | 檔數 | 大小 |
|---|---:|---:|
| Animations | 126 | 76.9MB |
| Demo/Characters/MCUE5v2 | 85 | 80.3MB（SKM_MCUE5v2 + SKM_MCUE5Fv2 各約 17.5MB、Skeleton `SKM_MCUE5v2_Skeleton` 92KB、黑白兩套貼圖） |
| Demo/Objects | 30 | 0.6MB（Book/Coconut/Drill/Hammer/Hat/Jug/Microphone/Staff/VendingMachine 道具） |
| Demo/Levels | 2 | 1.5MB（LVL_Demo_01 + BuiltData，不可進包） |

骨骼：UE5 Mannequin 系（MCUE5v2），與 GASP UEFN 同族，retarget 到現行 MakeHuman / 未來 MetaHuman 路徑一致。
Demo 角色本體不用（風格不合），只取動畫；Demo 貼圖 80MB 不進包。

### 動畫分組（126 支）與 Nightmare 用途

- **Undead（4）**：`am_Undead_Trans_UndeadFours`、`am_UndeadFours_Eat_01/02`、`am_UndeadFours_Trans_Undead`
  → 感染者四肢著地進食/轉換，Hover 型或特殊感染者候選（玩法未定，先列管不偷渡）。
- **Injured（15）**：InjuredBelly idle×3、turn 90/180、walk fwd（+NoRM/start/stop/lookaround）、drop to floor/get up/loop
  → 感染者受傷蹣跚、倖存者低體力/倒地、NPC 受傷狀態。**本包最高價值組。**
- **ProneCrawl（3）**：crawl start/stop、stand↔prone transitions → 倒地爬行感染者/倖存者倒地。
- **Fight（4）**：knockdown/kickdown A/B 配對 → 近戰擊倒反應（攻擊型態未定，先列管）。
- **Locomotion 散件**：Drunk walk+idle、Swagger walk、OrcHammer 8 向 walk（+NoRM，持重物姿態）、
  PretendHorse trot（喜劇，不用）、Cine staff walk。
  → Drunk/Swagger 可作感染者不穩步態變體；OrcHammer 8 向可作持重物/拖行參考。
- **Idle/Interaction**：Idle×6（look around、scratch arm、hat tip、wave、point、talk）、
  Emotions×12（frustrated/sad/excited）、Moonshine drink、Piano sit/play、VendingMachine grab/hit、
  Spellbook、Drill、Propose、Dance×19、Sing、Stinky、BallBalance。
  → 倖存者/NPC 生活感 idle（look around、scratch arm）、Hotel 鋼琴互動、Moonshine 酒瓶互動；
  Dance/Sing/Propose/PretendHorse 與恐怖基調不合，不採用。
- **缺口**：無 reload、無 pickup/use 通用、無 hit reaction 專用、無 death（Fight knockdown 可部分替代）——與 GASP 缺口相同，
  仍需自製或之後補。

### 動畫精選短名單（retarget 優先序）
1. Injured walk fwd NoRM + idle 01/03 + drop/getup（感染者+倖存者共用）
2. UndeadFours eat 01/02 + transitions（感染者）
3. ProneCrawl 三件（倒地）
4. Drunk walk NoRM、Swagger walk NoRM（步態變體）
5. Idle look around / scratch arm、Piano play、Moonshine drink（NPC 生活感）
每支 0.1–1MB，精選約 20 支 retarget 後約 10–15MB，cooked 風險低。

## Cooked / 打包風險

1. **OldWest 全包 9.61GB**：若 demo map 或 master material 被引用而拉入全包貼圖，包體會爆炸。
   對策：只引用精選 mesh 的無後綴版；貼圖 MaxTextureSize cap 1024（近景 2048）；demo maps 不進 cook 清單；
   cook 前跑引用審計（`cook -iterate` / asset audit）確認 OldWest 進包量。
2. **_NN_ Nanite mesh**：單件 20–80MB 且需 Nanite usage flag（步槍材質已有同類警告），預設不用。
3. **MC Demo**：角色貼圖 80MB + LVL_Demo BuiltData，只取 Animations 資料夾精選 clip，Demo 全不引用。
4. **gitignore 缺口**（見結論）：commit 前必補 `Content/OldWest/`、`Content/MC_Sample/`。
5. Content 總量 14.99GB，StonePineForest 3.06GB 引用未核實問題仍在，與 OldWest 一併在打包批處理。

## 待使用者確認

- Dirt & Grime Decals 加入位置（專案內找不到，需重新對 Nightmare 加入或告知路徑）。
- VOL2–4 是否要補下載（VOL2 工具、VOL3/4 內容未盤；現有三包已覆蓋室內/小鎮/工業，優先序低）。
- Megascans 5.8 訊息原文/截圖（decal 貼圖組多半可手動匯入 5.8，listing 版本欄不合不等於不能用）。
