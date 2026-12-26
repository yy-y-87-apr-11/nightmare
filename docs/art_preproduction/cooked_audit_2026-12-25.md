# Cooked 體積審計（2026-12-25，唯讀離線盤點）

SSH `whoami=laptop-1kvutb9r\nightmare-agent`，使用者 PIE 中，未碰 Editor／build／agent clone 檔案。

## Content 總量
3682 檔、15.47 GB（agent clone）。

| 目錄 | 檔數 | MB | code 引用 |
|---|---|---|---|
| OldWest | 871 | 9735.8 | 21 處（精選件） |
| StonePineForest | 457 | 3136.8 | 0 |
| WesterTown | 430 | 1229 | 38 處 |
| SampleAnimationPack | 173 | 494.9 | 0（mocap 已回朔，retarget 輸出在 Art） |
| sA_Megapack_v1 | 571 | 481.5 | 0 |
| Art | 588 | 455.5 | 本體 |
| MC_Sample | 246 | 159.3 | 0（尚未 retarget） |
| DirtGrimeFree | 46 | 62.7 | 6 處 |
| Advanced_AI_SpawnSystem | 66 | 34.5 | 0 |
| Audio | 15 | 14.4 | 本體 |

GameDefaultMap／EditorStartupMap 均為 `/Game/Map/L_Dev`。

## 結論
- 未引用 bulk 約 4.3 GB：StonePineForest 3.14GB、sA_Megapack 0.48GB、SampleAnimationPack 0.49GB（回朔後可移）、Advanced_AI 0.03GB。cook 只打包引用鏈，這些不進 cooked，但拖慢 Editor 掃描／PIE 載入與磁碟。
- OldWest 9.7GB 只用精選約 16+7 件；`_NN_` Nanite 版 mesh 單件 48–80MB（SM_Door_NN 80MB、SM_Piano_NN 58MB）未使用，貼圖單張至 51MB。精選搬移或刪 _NN_ 可省數 GB。
- Demo maps：OldWest Demonstration/Overview ×9、StonePineForest 大地圖 4 張共約 352MB、sA/MC/SampleAnim/AI demo 約 15 張；皆非 default map，不進 cook，建議移出 Content 或排除。
- 最大單檔：MetaHuman SurvivorPrototype 112MB（assembly 未完成，放很後面）。
- WesterTown 1.23GB 有實際引用，岩石 mesh 54MB、貼圖 47MB，cap 已做 1024 一批，cook 體積待實際 cook 量測。

## 建議（待使用者核准才動檔）
1. 移出未引用 bulk 至 Content 外備份（StonePineForest／sA／SampleAnimationPack／Advanced_AI），約省 4.3GB，PIE 載入直接受益。
2. OldWest 只留精選件＋cap 貼圖，刪 _NN_ 版。
3. Demo maps 全數排除 cook／移出。
4. 實際 cook 一次量 cooked 體積（需 Editor 關閉時）。
