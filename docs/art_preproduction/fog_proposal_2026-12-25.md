# 霧詳細處理提案（2026-12-25 PIE 回饋）

現行 gameplay（未擅改）：ExponentialHeightFog density **0.50**（使用者定案）、
StartDistance 250cm、inscattering (0.34,0.40,0.46)、height falloff 0.0035、
volumetric extinction 4.0、max opacity 1.0。霧目前**不隨回合階段變化**；
截圖中濃度差異來自視角高度/距離與 height fog，不是時間系統。

## 變體（capture only，NIGHTMARE_FOG_VARIANT）
| 變體 | 改動 | 預期 |
|---|---|---|
| current | density0.50 start250 | 基準 |
| start0 | StartDistance 0 | 近身也起霧，回到原定案，近地細節較糊 |
| density035 | density 0.35 | 能見度約增至 15–18m，建築可讀性升，恐怖壓迫降 |
| inscat | inscattering 壓暗偏藍 (0.20,0.26,0.34) | 減少洗白/灰綠奶霧，夜感強 |
| height | falloff 0.008 | 霧更貼地，屋頂/招牌較清，地面仍濃 |
| phase | density0.38 start100 extinction6 | 模擬狂潮相位：中距更悶、近身微霧 |

## 建議（待使用者拍板）
1. 探索期：density 0.42–0.45 + inscat 壓暗 + height falloff 0.006，
   StartDistance 150cm（折衷 0 與 250）。
2. 狂潮期（150s 後）：density 緩升至 0.50、extinction 4→6，
   用霧做階段體感（配合公告/音效），結束前緩降。
3. 不建議 density 低於 0.35：L4D2 式「半棟建築能見度」會消失。
拍板前 gameplay 維持 density 0.50 / start 250 不動。

## Decision applied 2026-12-25
Extinction comparison showed VolumetricFogExtinctionScale is the effective
thickening knob (density/StartDistance/height falloff saturated or inert).
Gameplay now: extinction 4.0 (t0) -> 4.4 (60) -> 5.0 (150) -> 5.6 (240)
-> 6.0 (300), inscattering lerp to shallow red (0.40,0.34,0.38),
density frozen 0.50. Proof: captures/fog_gameplay/contact.png.

## Red strengthening 2026-12-25 (PIE feedback)
Red was imperceptible at (0.40,0.34,0.38); strengthened in two steps to
inscattering end (0.62,0.28,0.30), moon lerp to (0.86,0.54,0.58),
luminance ~unchanged to avoid light pollution. Extinction 4->6 unchanged,
density frozen 0.50. PIE feel pending; capture centre R-G 7.3->12.6 at t240.

## Status 2026-12-25 evening
Fog extinction 4->6 + red inscattering (0.62,0.28,0.30) / moon
(0.86,0.54,0.58) retained through rifle mocap rollback; density frozen
0.50, StartDistance 250. Whole-round PIE feel still pending.
