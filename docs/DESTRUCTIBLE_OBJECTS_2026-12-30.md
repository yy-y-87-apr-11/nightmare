# Destructible 物件批（2026-12-30，分支 destructible-objects）

管線：全部用同一個 `ANightmareDestructibleCrate` 類，靠 mesh／血量／質量／
碎片分級區分。碎片約 7 塊木板、不重生。子彈預設傷害 50。
本批先 merge 棺材分支 `coffin-destructible` 的尺寸／質量分級進此分支。

## 本批新做（原已是物理物件、血量鎖 100000 不可破壞）

| 物件 | 數量 | 地圖位置（座標） | 血量 | 質量 | 備註 |
|---|---|---|---|---|---|
| 寶箱 SM_Chest_05c | 3 | CommonHouse 二樓成群 (1120,835)、(1215,868)、(1305,828)，樓板 GroundZ+500 | 150hp（三槍） | 30kg | 破壞掉 1 個隨機物品（ItemRoller roll，CHESTLOOT log） |
| 椅子 SM_Chair_04a/05a | 6 | Hotel 撲克桌四周 (-1100,520)、(-1100,790)、(-1240,650)、(-960,650)；CommonHouse 餐桌旁 (1150,590)、(1150,815)；室內地板 GroundZ+120 | 50hp（一槍） | 12kg | 小碎片 |
| 扶手椅 SM_Armchair_01a | 1 | Hotel 大廳鋼琴簇旁 (-1420,1180)，GroundZ+120 | 100hp（兩槍） | 35kg | |
| 撲克桌 SM_Pokertable_01a | 1 | Hotel 大廳 (-1100,650)，GroundZ+120 | 150hp（三槍） | 60kg | 桌上燭台是獨立物件，桌破後燭台掉落 |
| 餐桌 SM_Table_01a | 1 | CommonHouse (1150,700)，GroundZ+120 | 100hp（兩槍） | 40kg | |
| 後院長椅 SM_Bench_01a | 1 | 後院 (-250,2320)，GroundZ | 100hp（兩槍） | 25kg | 鋼琴椅 SM_Piano_01b 不做（拆散鋼琴成組陳設） |

## 先前已可破壞（本分支含棺材）

| 物件 | 數量 | 地圖位置 | 血量 | 質量 |
|---|---|---|---|---|
| 木箱 SM_Crate_01a | 10 | Hotel 門廊／招牌、House 招牌空地／客廳、街道簇 | 100hp | 6kg |
| 木桶 SM_Barrels_03a | 10 | 同上五區 | 100hp | 10kg |
| 棺材 SM_Coffin_01b＋蓋 | 4 | 後院水塔東側直立 3 具 (-1935,1920/2075/2230)、躺棺 1 具 (-1750,1850) | 100hp | 80kg |

## 未做（之後批次）

- 裝飾木桶／補給箱（靜態，需先轉物理）、馬廄木箱簇一致化
- 牛車 SM_Cart_01a（路障原型候選，先定玩法）
- 水槽（程序水面）、廁所小屋
- 不破壞：鋼琴、火爐、地毯、燭台、建築、圍籬、水塔

## 驗證

Acceptance 新增 FURNITURE_ACCEPT：六種分級 hp/mass 核對、寶箱三槍破＋
掉 1 個 loot、椅子一槍破。結果見 commit 後回報。
