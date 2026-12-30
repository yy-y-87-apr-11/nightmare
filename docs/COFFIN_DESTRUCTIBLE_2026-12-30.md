# 棺材破壞（coffin-destructible 分支，2026-12-30 睡眠授權批）

狀態：分支 `coffin-destructible`，未 merge、未 push。等使用者 PIE 判讀後再決定合入。

## 實作

比照木箱/木桶既有可破壞管線（`ANightmareDestructibleCrate`），中型物件分級：

- 棺材（直立 3 具水塔東側 + 躺棺 1 具水塔南側，`SM_Coffin_01b` 本體 +
  `SM_Coffin_01a` 棺蓋 attached visual）：血量 100000（不可破壞）→
  **100hp = 兩發預設子彈（50dmg）**，質量維持既有 **80kg**（推擠 delta-v
  介於木箱與馬車之間，既有 `ComputeShoveDeltaV` 分級不變）。
- 碎片：維持約 **7 塊**木板碎片、不重生（5 秒後消失，同木箱）。
  新增尺寸/質量分級：碎片長度依物件最長邊（木箱 ~90cm → scale ~0.9；
  棺材 217cm → 上限 1.7）、每塊質量依物件質量（木箱 6kg → 2kg 下限；
  棺材 80kg → 約 11.4kg）、散佈範圍依物件 bounds。碎片加 `CrateDebris`
  tag 供驗收計數；`CRATEBREAK` log 加 tag/mass/debris 數。
- Acceptance 新增棺材情境（`SpectatorObserver` phase 0）：第二具未受損
  棺材 100hp/80kg、第一發剩 50hp 不破、第二發破、碎片約 7 塊；
  phase 2（>6.5 秒後）重數棺材數確認不重生。
- Capture 新增 env 開關 `NIGHTMARE_CAPTURE_COFFIN_BREAK=1`：躺棺破壞
  前/後各一張（capture-only 燈，log 標明，非 gameplay 光照）。
- Spec 新增棺材級距測試（100hp/80kg 兩發破、碎片分級、推擠分級）。

未動：馬車/寶箱/鋼琴等其他 `SpawnPhysicsModel` 物件維持不可破壞；
子彈傷害、衝量、impact damage 門檻不變。

## 驗證（遠端 UE 節點，nightmare-agent）

身分：SSH `whoami` = `laptop-1kvutb9r\nightmare-agent`，host key 與既有
known_hosts 一致。Editor 當時未開，build 未被擋。分支 9 檔同步到 agent
clone 驗證，同步前原檔備份在 `D:\DDD\agent\coffin-backup-20261230\`
（capture 兩檔含未 commit 的 punch-feedback 批次，其餘與 HEAD 一致）。

- Build：成功（112s，`build_20261230_005546`）；其後 capture 燈光時序
  小修兩次增量 build 成功（46s、17s）。
- Automation tests：247 項，246 成功、1 失敗。唯一失敗為既知
  `Nightmare.Music...keeps volumes balanced and audible`（與本批無關，
  先前批次即有 Music 既知失敗）。新增棺材 spec 成功：
  `coffin-class medium prop: 100hp/80kg, two hits break, debris sized up`。
- Acceptance：**74 PASS / 0 FAIL**（`acceptance_20261230_005855.log`）。
  棺材關鍵行：
  - `COFFIN_ACCEPT before count=4 hp=100/100 mass=80`
  - `COFFIN_ACCEPT hit1 broke=0 hp=50`
  - `COFFIN_ACCEPT hit2 broke=1 debris 7->14 coffins 4->3`
  - `COFFIN_ACCEPT no-respawn coffins 4->3 after >6.5s`
  - `CRATEBREAK tag=CoffinProp mass=80 debris=7`，碎片
    `lenScale=1.70 mass=11.4`（對照木箱 `lenScale=0.94 mass=2.0`，
    同為 7 塊，全部 simulating=1）。
  - 既有棺材 impulse 情境仍 PASS（moved=209.7cm）。
- 抓圖（capture-only 燈、非 gameplay 光照，log 標明
  `captureLight=capture-only`）：躺棺破壞前/後。
  `COFFINCAP before hp=100/100 mass=80`、`hit1 broke=0 hp=50`、
  `hit2 broke=1`、`sequence done debris=7`。
  親眼判讀：破壞前躺棺完整（六角棺蓋）+ 背景 3 具直立棺材；
  破壞後躺棺消失、地面約 7 塊長木板碎片、直立棺材完好。
  （第一輪 Delay=5 破壞前圖過暗，Delay=9 後正常；warmup 圖保留。）
  圖檔：agent clone `Saved\LoopEngineering\coffin_break_20261230_*.png`，
  本機 worktree `captures/` 有破壞前圖；破壞後圖本機副本在傳輸中
  因服務重啟 + 遠端斷線損壞，遠端原檔完好
  （SHA256 前綴 `729F581158E1C2C3`），待連線恢復再取回。

## 遠端狀態（重要）

2026-12-30 01:08 後遠端節點斷線（scp timeout、SSH 連不上，疑 PC
睡眠/網路中斷），依停止條件停在安全狀態：**agent clone 工作樹仍是
本分支 9 檔 + 已 build 的 DLL，尚未還原備份**。連線恢復後應先把
`D:\DDD\agent\coffin-backup-20261230\` 還原回 agent clone 並重 build，
或由使用者決定直接合入本分支後再同步。主工作樹與遠端分支未動，
未 merge、未 push。

## 工時與使用量（中型物件管線成本評估）

- 開始：2026-12-30 00:52（+08，任務下達）；施工 00:53 起。
- 驗證完成：01:07（抓圖序列 log 時間）。其後 01:08–01:28 為傳輸
  等待/斷線，不計入工時。
- 實際工時：約 **15 分鐘**牆鐘（含 build 112s + tests 62s +
  acceptance 約 105s + 抓圖三輪與兩次增量 build 的等待）。
  純施工（盤點+改碼）約 5 分鐘，其餘為遠端驗證等待。
  對照：木箱+木桶首批（2026-12-26）約 88 分鐘含管線建立約 61 分鐘；
  本批中型物件沿用管線，成本主要在驗證而非實作。
- Token 使用量：本環境無法取得精確計量，以下為估計——依本批
  對話與工具輸出量（盤點 grep、9 檔 diff、build/test/acceptance
  log 摘要、3 張抓圖判讀）粗估約 **6–9 萬 tokens**，非精確數字，
  僅供量級評估。

## 未驗項

- 真人 PIE 手感：棺材兩槍破的體感、碎片大小/飛散是否合理、直立棺材
  破壞時棺蓋（attached visual）隨本體一起消失的觀感。
- 多人：破壞走既有 `MulticastBreakFX` 複製路徑（同木箱），未做真雙機驗證。
- Low preset / 正式霧效下的碎片可見度（抓圖為 capture-only 燈）。
