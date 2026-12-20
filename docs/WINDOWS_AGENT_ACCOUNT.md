# Nightmare — Windows 小權限 UE 驗證帳號（逐步建立）

> 目標：建立專用標準使用者（建議 `nightmare-agent`），只能存取 Nightmare 專案目錄、執行 UE 5.8 與編譯工具，經 SSH 金鑰供助理遠端 build／test。不要給系統管理員，不要把密碼給助理。

## 權限邊界

| 資源 | 權限 | 理由 |
|---|---|---|
| Nightmare 專案目錄 | Modify | git pull、UBT 寫入 `Binaries/`、`Intermediate/`、`Saved/`、LFS 物件 |
| UE 5.8 安裝目錄 | Read & Execute | 執行 `UnrealEditor.exe`／`UnrealEditor-Cmd.exe`／UBT；不改引擎 |
| Visual Studio Build Tools／Windows SDK | Read & Execute | MSVC 編譯與連結 |
| 該帳號自己的 profile（`C:\Users\nightmare-agent`） | 完整（預設） | `.ssh\authorized_keys`、git 設定、`AppData\Local\UnrealEngine` DDC／shader cache、暫存檔 |
| 其他使用者的 profile、個人文件 | 無（預設即不可讀） | 最小權限 |
| 系統設定、安裝軟體、防火牆 | 無（標準使用者） | 變更需管理員另行同意 |
| GitHub token／密碼 | 不存放 | PC 只需 pull 公開 fork；push 由助理經 GitHub 連接器完成 |

注意：SSH 工作階段適合無頭編譯與 Automation Test；GUI Editor 若由 SSH 啟動，不會出現在使用者桌面。Editor／UnrealMCP 互動操作由使用者在桌面啟動 Editor，或另行安排互動工作階段。

## 步驟 0：蒐集現況（只讀）

優先用唯讀蒐集腳本（不需管理員、不改任何設定；自動偵測 UE 安裝、VS／MSVC、Windows SDK、Git／LFS、sshd／Tailscale 服務與本機使用者，`ue.local.env` 只讀 `UE_ROOT` 一行，輸出請先檢查再貼出）：

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\Collect-AgentSetupInfo.ps1 -ProjectPath "D:\DDD\nightmare" -Copy
```

`-ProjectPath` 換成實際專案路徑；若腳本就放在專案 `Scripts\` 內，可省略該參數自動偵測。`-Copy` 會把報告複製到剪貼簿。

或手動執行（管理員 PowerShell）：

```powershell
$PSVersionTable.PSVersion
Get-ComputerInfo -Property WindowsProductName, WindowsVersion, OsBuildNumber
Get-LocalUser | Select-Object Name, Enabled
Get-Service sshd -ErrorAction SilentlyContinue | Select-Object Name, Status, StartType
```

並確認三個路徑：專案目錄（例 `D:\DDD\nightmare`）、UE 根目錄（例 `C:\Program Files\Epic Games\UE_5.8`）、專案 `ue.local.env` 內的 `UE_ROOT`。

## 步驟 1：建立標準使用者（管理員 PowerShell）

密碼由使用者自行設定並保管，不要傳給助理。SSH 金鑰登入仍建議帳號設有強密碼（空白密碼帳號受 Windows 登入政策限制）。

```powershell
$Password = Read-Host "Set password for nightmare-agent" -AsSecureString
New-LocalUser -Name "nightmare-agent" -Password $Password -FullName "Nightmare UE Agent" -Description "Limited UE build/test account for Nightmare" -PasswordNeverExpires
# 用 well-known SID 指定群組（Users=S-1-5-32-545、Administrators=S-1-5-32-544）；
# 內建群組名稱會隨 Windows 語言在地化（zh-TW 不是 Users/Administrators），SID 不會。
Add-LocalGroupMember -SID "S-1-5-32-545" -Member "nightmare-agent"
# 確認不在 Administrators
Get-LocalGroupMember -SID "S-1-5-32-544" | Select-Object Name
```

## 步驟 2：目錄 ACL（先唯讀檢查，不要直接遞迴授權）

2026-12-16 已確認的實際路徑：主帳號專案在 `D:\DDD\nightmare`，UE 5.8 在
`D:\Epic Games\UE_5.8`。`D:\DDD\nightmare` 是主帳號的工作副本；依「各自
clone」原則，**不要**直接對它給 `nightmare-agent` Modify。agent 專用 clone
位置已於 2026-12-18 由使用者確認為 `D:\DDD\agent\nightmare`。

先在管理員 PowerShell 唯讀檢查現有 ACL（不改任何權限）：

```powershell
icacls "D:\DDD"
icacls "D:\Epic Games\UE_5.8"
icacls "D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
```

UE 安裝目錄通常已允許一般使用者 Read & Execute；若檢查結果已足夠，
**不要**對整個 UE 目錄跑 `icacls /grant ... /T`——那會遞迴改寫大量檔案的
ACL，慢且難以回復。只有在實際以 `nightmare-agent` 執行 UE 失敗、且確認是
權限問題時，才針對缺少的目錄做最小範圍授權。

建立 agent 父目錄，只對該目錄授權（繼承到之後 clone 的子目錄，不加 `/T`
逐檔改寫）；clone 本身之後由 agent 自己產生：

```powershell
New-Item -ItemType Directory -Force -Path "D:\DDD\agent" | Out-Null
icacls "D:\DDD\agent" /grant "nightmare-agent:(OI)(CI)M"
icacls "D:\DDD\agent"
```

專案目錄若在其他使用者 profile 底下（例 `C:\Users\<主帳號>\...`），小權限帳號預設進不去；建議把專案放在獨立路徑（例 `D:\Nightmare\nightmare`），不要為了方便開放整個主帳號 profile。

## 步驟 3：首次登入產生 profile 與快取目錄

以 `nightmare-agent` 登入一次桌面（或 `runas /user:nightmare-agent powershell`），讓 Windows 建立 profile；接著在該帳號下：

```powershell
whoami
git --version
git lfs version
New-Item -ItemType Directory -Force "$env:USERPROFILE\.ssh" | Out-Null
```

## 步驟 4：SSH 金鑰與 sshd 限制（管理員）

1. 安裝 OpenSSH Server（設定 → 系統 → 選用功能），服務設為自動啟動。
2. 把助理公開金鑰寫入 `C:\Users\nightmare-agent\.ssh\authorized_keys`，並修正 ACL（僅該帳號與 SYSTEM 可存取）。
3. `C:\ProgramData\ssh\sshd_config` 加入（先備份原檔）：

```text
PubkeyAuthentication yes
PasswordAuthentication no
AllowUsers nightmare-agent
```

4. 防火牆：OpenSSH 規則只允許 Tailscale 網路（遠端位址限制為助理裝置的 Tailscale IP，或介面限制），不對公網開放。
5. 重啟 `sshd` 服務。

## 步驟 5：驗證（逐項）

- [ ] `nightmare-agent` 不是 Administrators 成員
- [ ] 該帳號可寫專案目錄、不可寫其他使用者文件、不可安裝軟體
- [ ] 該帳號可執行 `UnrealEditor-Cmd.exe -help` 類無頭指令
- [ ] 專案內 `Scripts\build_and_test.ps1 -RunTests` 以該帳號跑通
- [ ] 助理經 Tailscale＋SSH 金鑰登入成功，`whoami` 為 `nightmare-agent`
- [ ] 密碼 SSH 登入被拒；公網無法連 22

## 撤銷

刪除 `authorized_keys` 中助理公鑰、停用 OpenSSH Server、停用或刪除 `nightmare-agent` 帳號、Tailscale 管理台移除 `muse` 裝置，任一即可切斷存取。

## 背景運行模式（與主帳號同時使用）

可以。`nightmare-agent` 不需要登入桌面：SSH 服務在背景接受連線，build／Automation Test 以該帳號在背景工作階段執行，使用者同時以主帳號操作電腦不受影響（僅共享 CPU／RAM／GPU／磁碟資源，編譯時可能變慢）。

- 鎖定畫面不影響背景工作；睡眠／休眠會暫停，遠端驗證期間建議接電源並停用睡眠。
- GUI Editor 在背景工作階段啟動不會顯示在使用者的桌面；互動 Editor 由主帳號啟動，或切換使用者登入 `nightmare-agent` 操作（同一時間只有一個前景桌面）。
- **建議 agent 與主帳號使用各自的專案 clone**（例 `D:\DDD\agent\nightmare` 與主帳號自己的目錄），經 GitHub fork 同步，避免同時切分支、Editor 鎖檔與 `Intermediate` 衝突。
- 編譯資源可限制：UBT 平行度、程序優先權，或約定只在使用者閒置／指定時段跑完整 build。

## 每次開機後的恢復步驟

設定完成後，每次開機使用者只需：

1. 開機並連上網路（若有 BitLocker 開機 PIN，先完成解鎖；到 Windows 登入畫面即可，不必登入桌面）。
2. 接上電源，確認不會自動睡眠（或告知助理可用時段）。
3. 通知助理「電腦開好了」；其餘由助理遠端檢查。

不需要重做：Tailscale 裝置批准、SSH 金鑰、帳號與 ACL 都是持久設定；Tailscale 與 OpenSSH Server 服務設為自動啟動，開機後在背景自行上線。

助理接手時的恢復檢查：Tailscale 連通 → SSH 登入 `nightmare-agent` → 確認專案分支與工作樹狀態 → 檢查上次 build／test log 與是否有殘留程序 → 從中斷點繼續（UBT 增量編譯會重用已完成產物）。

例外：GUI Editor／UnrealMCP 不會自動出現在桌面，需要互動操作時由使用者啟動 Editor；Windows Update 重開機後同樣只需回到登入畫面並通知助理。
