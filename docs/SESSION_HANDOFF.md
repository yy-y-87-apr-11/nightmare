# Nightmare — 新 Session 精簡交接（2026-12-20）

> 開新 chat 時把本檔貼給 Agent，或說「依 docs/SESSION_HANDOFF.md 繼續」。

## 現況（一句）

**第一版可玩成果（2026-12-20）**：UE 5.8 編譯成功、104 Spec 全過、無頭驗收 13/13、使用者 PIE 完整 round 確認生存勝利。主選單→開局生成→失敗/勝利 popup（凍結＋10 秒倒數＋繼續/回選單）全流程可跑。

## U9 驗證（Spec 已過；PIE 待勾）

| 契約 | Spec | PIE |
|------|------|-----|
| 10 格體力＋4 格預留；頭青綠／尾深紅可辨 | Success | `[ ]` `GAMEPLAY_SLICE` U9.1–U9.3 |
| 三格空／持有；撿入亮、用盡回空；選中金框 | Success | `[ ]` U9.4–U9.6 |
| 加速／跳躍／勝負／敵人／視角色塊 | Success | `[ ]` U9.7 |
| 測試模式關＝無常駐字；開才有數字／WASD | Success | `[ ]` U9.8 |

清單全文：`docs/GAMEPLAY_SLICE.md` §7.3.1；Editor 步驟：`docs/EDITOR_DEV_SETUP.md` 步驟 11。通過後把 `[ ]` 改 `[x]` 並在 Editor 文件「勾選紀錄」記日期。

## PIE 備註

- 進關看**畫面左上色塊**，不要再找 `Stamina: 1000 / 1000`
- 要對數字：選中 Pawn → Details → **Nightmare|HUD → Test Mode Hud**
- **LMB** 沿相機方向射長條灰盒子彈（spd≈6000、dmg≈**50**＝Max/20）；敵人 debug 顯示 `HP cur/max`
- **V** 切 1P／3P；3P 預設右肩，準心不應被身體擋住。Details 可改 `CameraShoulder` 為 Left
- 玩家體力預設 **1000**（drain 5/s ≈200s 純耗盡；SurviveDuration 120 可撐過）；敵人 HP roll **50–700**
- P12 仍有效：Hover 球／Walk 方塊
- 牆要擋：`BP_GrayCube` → CubeMesh → **BlockAll** → Compile → Ctrl+S

## 站區高度

權威地面 `GS_LotPad`；`STATION_Z=100`；勿對齊 Landscape Z。

## PIE 前修正（fork 分支 `fix/pie-contract-alignment`，2026-12-20 已編譯／Spec／PIE／無頭驗收）

- 開局初始生成：敵人 2、物品 3（Start／Restart 皆然），不再等排程才有敵人／物品。
- 敵人 toast 與頭上 HP debug 字改由 `bTestModeHud` 控制（U9.8）。
- 失敗 popup 期間凍結場上敵人／物品／子彈；繼續／回選單時清除子彈並重置 session。
- 新增 Spec `Nightmare.PieContract` 覆蓋上述契約；本機先跑 `Scripts/build_and_test.ps1` 再 PIE。

## 請你（下一 Session）

1. **PIE 勾 U9**（`EDITOR_DEV_SETUP` 步驟 11／`GAMEPLAY_SLICE` §7.3.1）
2. **PIE 驗 §7.3 流程**（若尚未）：主選單 → 開始遊戲 → 體力歸零 popup／倒數／繼續／回選單
3. **PIE 敵人步驟 10**（若尚未）
4. 美術換皮（U9 預留格可換成正式圖示）

## 樓層問題（2026-12-20 使用者 PIE 回報；round 跑完後已修，待 PIE 複驗）

1. 玩家在二樓、敵人在一樓，敵人仍可撞到玩家（觸碰判定未分樓層）。
2. 飛行（Hover）敵人上不了二樓（高度跟隨地面，未追玩家樓層）。

修法：觸碰加 Z 距離 gate（中心差 >180 不算命中）；Hover 追擊時 desired Z 取 max(地面+160, 玩家 Z+70)，可升到二樓。Walk 爬樓梯/找路未做，之後再決定。

## Milestone：濃霧月光靜態場景+寫實角色（2026-12-20，分支 `art/static-scene`）

- 濃霧月光：修改現有 ExponentialHeightFog（勿生成第二個，會衝突），density 0.50、start 0、height falloff 0.001、冷灰 inscattering、FogCutoffDistance 0、volumetric extinction 4.0；方向光改月光 1.2 冷藍。能見度約半個建物，使用者 PIE 確認「非常好」。
- 碰撞：灰模隱藏但保留碰撞，只關破窗入口（GS_StoreWall_S_R、GS_StoreWindow*）；南牆右段無碰撞為取捨。
- 店內：中空內部、玻璃牆、破窗入口、店門貼框向內打開、貨架 CC0 材質；圍籬移店後。
- 角色：Mint CC0 寫實倖存者/感染者靜態模型，程序式浮動搖晃；無骨骼動畫為已知限制。
- 驗證：build 成功、Automation Tests 106 全過、headless acceptance 13/13。
- 下一 part：可互動撿取物品物件/材質（L4D2 寫實風）+ 角色動畫。
- 注意：snapshot 只推文字檔，CC0 二進位與 Content/Art uasset 未進 GitHub，靠 build/import 腳本重生。

## Milestone：NPC隊友+多人找房+HUD標籤（2026-12-21，分支 `art/static-scene`）

- 撿取物品：醫療箱/鏽罐/噴霧罐 CC0 模型、增益綠減益紅標籤、物品欄圖示名稱、撿取/使用 toast。
- 角色：MakeHuman CC0 寫實骨骼倖存者 Idle/Walk/Run（CMU mocap），Hover 俯身 Drag 游泳姿態 vs Walk 直立 Shamble。
- NPC隊友：預設1（首頁0-3、隊伍上限4含真人），生存型優先序撿用>逃離>攻擊，障礙/定期跳躍，頭頂標籤+HUD toast。
- 多人：首頁找房介面、Steam測試AppId480+Relay、host權威、沒血變觀察者飄浮無能力、全滅才popup。雙機Steam實測未做，需standalone。
- 碰撞恢復、出生安全點、首頁版面修正。
- 驗證：build成功、Automation Tests 141全過、acceptance 17/17，使用者PIE確認動作/撿物。
- 注意：snapshot只推文字檔，二進位靠import腳本重生；Fab/Mixamo素材不可commit公開repo。
