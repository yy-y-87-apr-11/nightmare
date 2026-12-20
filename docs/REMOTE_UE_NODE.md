# Nightmare — 遠端 UE 5.8 驗證節點（方案）

> 目的：讓助理能實際編譯、跑 Automation Spec、操作 Editor 並取得 PIE 證據，而不是只做靜態檢查。
> 狀態：方案稿，待使用者選定路線並完成本機設定。

## 1. 為什麼助理環境跑不了 UE Editor

助理 VM 現況（2026-12-14 實測）：Ubuntu 24.04、4 CPU、約 8 GB RAM（可用不足 1 GB）、無 GPU（無 `/dev/dri`）、磁碟可用約 148 GB。

Epic 對 UE5 Linux 的建議約為 32 GB RAM 與 RTX 2080 等級 GPU（8 GB VRAM）。官方 Linux 容器映像（`ghcr.io/epicgames/unreal-engine:dev-slim-*`）約 35–40 GB，且需 Epic 帳號連結的 GitHub 權限才能拉取，EULA 亦禁止公開散布。即使只跑 `-NullRHI` 無頭編譯／測試，8 GB RAM 在 UBT 連結與 Editor-Cmd 啟動時也極易 OOM，且 VM 會被部署替換、無法保存引擎與 DDC。因此「在助理 VM 裝 UE」不可靠，不採用。

## 2. 建議架構：使用者 Windows PC 作為 UE 節點

```text
助理 VM ──Tailscale 私有網路──> Windows PC（UE 5.8 + 專案 + Git LFS）
              ├─ SSH (22)：git pull、Scripts/build_and_test.ps1 -RunTests、讀 log
              └─ UnrealMCP TCP (55557)：Editor 內 actor 操作、截圖、關卡組裝
GitHub fork（yy-y-87-apr-11/nightmare）作為雙方同步的唯一來源
```

優點：用已安裝好的 UE 5.8 與真實 GPU／資產；編譯、Spec、PIE 截圖都在目標環境驗證；不需雲端費用；不對公網開 port。
限制：PC 需開機且 Tailscale／SSH／Editor 在需要時運行；PIE 的真人操作手感仍由使用者確認，助理負責自動化步驟、截圖與 log 證據。

## 3. 使用者本機設定（一次性）

1. **Tailscale**：在 Windows PC 安裝並登入 Tailscale；開啟助理提供的裝置批准連結，批准名為 `muse` 的裝置加入同一 tailnet。
2. **OpenSSH Server**：Windows 設定 → 選用功能 → 安裝 OpenSSH 伺服器；將服務設為自動啟動。防火牆只允許 Tailscale 網路介面／私有網路，不要對公網開放 22。
3. **SSH 金鑰**：把助理的公開金鑰加入該 Windows 使用者的 `authorized_keys`（若該使用者是系統管理員，Windows OpenSSH 預設讀 `C:\ProgramData\ssh\administrators_authorized_keys`，需注意檔案權限）。建議另建專用低權限 Windows 使用者，只給專案目錄與 UE 執行權限。
4. **專案**：clone fork 並 `git lfs pull`；確認 `ue.local.env` 的 `UE_ROOT` 指向本機 UE 5.8；先手動跑一次 `Scripts/build_and_test.ps1 -RunTests` 確認綠燈。
5. **Editor／MCP**：開啟專案 Editor，確認 UnrealMCP 在 TCP 55557 Listen（見 `docs/UNREAL_MCP.md`）。
6. **提供資訊給助理**：PC 的 Tailscale 名稱或 100.x 位址、SSH 使用者名稱、專案在本機的路徑。不要提供密碼或 token；SSH 只用金鑰。

安全：Tailscale ACL 可限制 `muse` 裝置只能連該 PC 的 22 與 55557；不用時可停用 SSH 服務或在 Tailscale 管理台移除 `muse` 裝置撤銷存取。

## 4. 連通後助理的工作流程

1. SSH 連入 → `git fetch`／切換指定分支 → 跑 `build_and_test.ps1 -RunTests` → 讀 summary 與 log。
2. 編譯／Spec 失敗：助理在本機工作副本修正、push 到 fork 分支，再遠端重跑，直到綠燈。
3. PIE／Editor：經 UnrealMCP 查 actor、套用關卡修改、`take_screenshot` 取證；需要真人輸入的驗收（移動、撿取、射擊手感）由使用者操作，助理對照清單記錄結果。
4. 驗收通過後更新文件勾選、PR 轉 ready 並合併。

## 5. 替代方案（不優先）

| 方案 | 適用 | 代價／限制 |
|---|---|---|
| GitHub Actions self-hosted runner（裝在使用者 PC） | PR 自動編譯＋Spec | 無互動 PIE／截圖；fork 的公開 PR 有 runner 安全風險，須嚴格限制觸發來源；PC 仍需開機 |
| 雲端 Windows GPU VM | PC 長期不可用時 | 持續費用、Epic 帳號登入與授權、映像與 DDC 維護、延遲 |
| 助理 VM 裝 Linux UE／容器 | 無 | RAM／GPU 不足、映像授權門檻、VM 替換不保存，見 §1 |

## 6. 連通驗收清單

- [ ] Tailscale 管理台可見 `muse` 與 Windows PC 兩台裝置
- [ ] 助理 SSH 登入成功（金鑰，無密碼）
- [ ] 遠端 `git status` 與分支正確，LFS 物件完整
- [ ] 遠端 `build_and_test.ps1 -RunTests` 完成並回傳 summary
- [ ] UnrealMCP TCP 連通，actor 清單與截圖成功
- [ ] PIE 步驟 10／11 與流程驗收有截圖／log 證據

## 7. 授權範圍（最小權限，待使用者確認）

連線分三層，每層獨立授權，缺一不可：

1. **Tailscale 裝置批准**：只讓助理 VM 以裝置 `muse` 加入 tailnet，取得私有網路身分；本身不給任何檔案或桌面存取。助理端是 client-only，只做對外 TCP 連線，不接受連入、不路由其他機器流量。
2. **SSH 金鑰授權**：只允許助理的 Ed25519 公開金鑰（指紋 `SHA256:i8UQzJ8GckQSZ8gp3jYTHvL8LAZ3v/KLnw6r7eonplc`）以指定 Windows 使用者登入。建議專用低權限使用者，NTFS 權限只開專案目錄；不給密碼、不給系統管理員。
3. **UnrealMCP TCP 55557**：Editor 開啟時才存在；此協定本身無身分驗證，必須靠 Tailscale ACL 與 Windows 防火牆限制只有 `muse` 裝置可連。

助理被允許的操作（僅限 Nightmare 專案）：git fetch／切分支、執行 `Scripts/build_and_test.ps1`、讀取專案內 log 與 summary、經 UnrealMCP 查詢／修改關卡 actor 與截圖。
未經另行同意不做：瀏覽專案外個人檔案、安裝／移除軟體、改系統設定或防火牆、刪除專案外檔案、存取瀏覽器／信箱／憑證、對公網開放任何 port。

撤銷方式（任一即可，立即生效）：Tailscale 管理台移除 `muse` 裝置；刪除 `authorized_keys` 中助理公鑰；停用 OpenSSH Server 服務；關閉 Editor（MCP 隨之消失）。
