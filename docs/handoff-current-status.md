# QCA6174 在 macOS 13.7 (Ventura) 的原生 Wi-Fi — 交接入口

**這是什麼**：讓 QCA6174（Acer Swift SF314-51 內建網卡）在 macOS 13.7 用原生 kext 上網，
不靠 HeliPort 之類的 userspace app。驅動是自己寫的 IOKit kext（`Ath10kMac.kext`），
透過 `IO80211Interface` + `apple80211` IOC 與 airportd 溝通。
VM 跑在 Acer `100.64.0.152`（QEMU/KVM + VFIO passthrough），guest 是 macOS 13.7。

**誠實狀態**：**可用但未完全打通。** 上網、掃描、點選連線、斷電重連都能用，但連線是
**驅動內部的 watchdog 完成關聯**（`Ath10kAssocWho=kernel_task`），不是 airportd 自己跑 4-way。
因此 System Settings 的 `Transmit Rate` / `MCS Index` 顯示 0，AWDL/AirDrop/漫遊/PMF 都沒有。

- Repo：`~/Data/Dev/qca6174-native`（GitHub `duckducktw/qca6174-macos`），分支 `ventura-io80211`
- HEAD：`ed6c5bb` — **已推上 origin**（local == `origin/ventura-io80211`）
- 目前部署：**v313**，`Ath10kMac` sha256 `80550e702a6bbc4d579723181200af010dbf5816c006182b5235887df7960d18`
- 逐輪實驗紀錄：`docs/HANDOFF.md` §6.x（本檔只寫現況與規則）

---

## 1. 目前實測結果（每個數字都註明來源）

| 項目 | 值 | 來源／條件 |
|---|---|---|
| 連線狀態 | `Ath10kConnectionState="connected-wpa2"`，SSID `QCA-TEST` | `ioreg -l -w0 -c Ath10kPCIDevice` |
| IP / 連通 | ping 1.1.1.1 4/4，avg 7.0 ms，0 % loss | guest 內 `ping` |
| 吞吐 | **46.7–47.2 Mbps**（5.84–5.90 MB/s，3 次一致） | 從 AP 本機 HTTP server 經 `curl --interface en1` 抓 64 MiB；舊的 84–88 Mbps 是走 en0（VM NAT）量的，作廢 |
| 發射功率 | **20 dBm**（`Ath10kTxPowerApplied="halfDbm=40 (20 dBm)"`） | v293 起真的送進韌體 |
| WMI runtime | `Ath10kWMIRuntimeStatus="active-msi-worker"` | 同上 |
| 協商标籤 | `Ath10kConnectionPHY="HT20-1SS"`、`APPLE80211_IOC_RATE` 回 65 Mbps | 與實測 47 Mbps 相符（AP 是 2.4G HT20），**不是低估** |
| UI 速率 | `Transmit Rate: 0`、`MCS Index: 0`；`PHY Mode: 802.11n` | `system_profiler SPAirPortDataType`；原因見 §4.1（driver 端已回正確值，airportd 取不到） |

舊的「效能約 1/12（72 Mbps vs VHT80 867 Mbps）」估計**已作廢**：72 Mbps 是我們自己的標籤，不是真實鏈路。

---

## 2. 不能弄壞的規則（每條附一句為什麼）

1. **`RegulatoryPolicy::ceilingHalfDbm` 必須 ≤20（半 dBm）。** 它同時是 `buildWMIRadio()` 的韌體 radio
   功率參數，`Ath10kWMI.hpp:319` 驗證 `mask<=20`；改大會讓 `buildWMIRadio` 回 false、runtime 停在
   `radio-build`、WMI 永不 active（v289–v292 就是這樣死掉的）。要調高我們自己的 assoc 功率，改
   `powerCeilingHalfDbm`。
2. **thread call 不可以從自己的 callback 裡重排自己。** xnu 會拒絕 `thread_call_enter_delayed` 自我重入，
   watchdog 只會跑一次（`Ath10kAutoJoinRuns=1`）；`THREAD_CALL_OPTIONS_ONCE` 改成 0 也救不了。
   retry 要走每秒在跑的 WMI runtime timer（`serviceRuntime()` 內每 10 s 踢一次）。
3. **`Ath10kWmiLive` / `Ath10kRecoveryPhase` 是舊字串，會騙人。** `endWMIRuntime()` 只改 `_wmiLive.active`，
   不更新屬性。判斷 runtime 死活只看 `Ath10kWMIRuntimeStatus`（`active-msi-worker` / `active-polling` = 活）。
4. **13-byte `APPLE80211_IOC_CARD_CAPABILITIES` 要回短格式（不帶 `version`）。** 帶了 capability byte 會位移，
   airportd 的 gate（`Apple80211Associate2` 讀 `ref+0x51` bit `0x40`）就讀不到，ASSOCIATE 直接回 `-3903`。
5. **事件投遞前必須先 `createEventPipe`**（在 `Ath10kVenturaInterface::newUserClient`），否則
   `postMessageIOUC` 回 `0xe00002c7`。
6. **不要呼叫 `Ath10kInfraInterface::createAndAttach`。** 它會留下未定義符號，kext 整個載不起來
   （v265–v270 全部失敗，`kmutil showloaded | grep -c Ath10k` = 0）。
7. **預設保留 hand-built publish；authoritative publish 只能 opt-in（`ath10kpub=1`）。** 實測框架不會替
   hand-built 介面發 BSD unit，硬走會讓 `en1` 消失。
8. **不要用 ad-hoc 簽章去拿 `com.apple.wlan.authentication`。** 執行即 SIGKILL rc=137，
   `amfi_get_out_of_my_way=1` 在 SIP 沒全關時無效。
9. **`runtimeASPM()` 不得因 readback 不符就回 false。** 這台 QEMU/VFIO 不吃 ASPM 寫入（bring-up 已記
   `write-ignored-continued`），一旦回 false，`finishRuntimePower()` 就失敗 → `_dmaQuarantine=true`，
   而 quarantine 會讓兩條重啟路徑（app restart、sleep/wake rematch）一起拒絕。v293 之前每次 runtime
   teardown 都變成「必須重開機」就是這個（v297 修）。
10. **disconnect 期間 firmware 不會補 HTT 完成事件，payload 要用丟的，不能殺 runtime。** 拆線（AP deauth／
    radio-off）時 CE4 已被韌體吃掉的 payload 永遠不會有 completion，舊碼把它當 wedge 回
   `data-tx-completion-timeout` → 整個 WMI runtime 收掉。現在記 `Ath10kDataTxDrainDropped` 後放手；
   真正該致命的只有 `ce-timeout`（韌體連命令都沒讀）。

11. **auto-join 的抑制窗不可以「到期後不再重排」。** `venturaDisassociate()` 每次都會開 15 秒
    `Ath10kAutoJoinSuppressUntilMs`（airportd 每次 join 前都先 disassociate），舊碼在窗內直接 return、
    不再排下一次 watchdog ⇒ 手動 `networksetup -setairportnetwork` 會把好好的連線弄掉而且永遠不回來
    （實測 rc=0、17 秒、`ConnectionState=disabled`、`AutoJoinPhase=suppressed-for-airportd`）。v306 修：
    窗內也照剩餘時間重排。
12. **runtime stop 的復原不要只依賴 `powerRestartAllowed()`。** 那需要 `_powerIOBlock==2`，而這台 VM
    從來不發那個 PM 通知（`Ath10kRuntimeRestartWhy="onStop=1 block=0 …"`），`prepareWakeRecovery()`
    也用同一個 gate 拒絕 ⇒ hook 會「requested 但什麼都沒發生」。v313 改成
    `powerRestartAllowed() || !powerIOBlocked()`，並用 `runtimeRecoverCall` 直接
    `terminate(kIOServiceRequired)` 讓 IOKit rematch。

---

## 3. 陷阱（照做，不要重新踩）

- **guest `/tmp` 每次重開清空**：`cwjoin`、`a2*`、`iocs`、`ctlrestart` 等工具要重推；`/tmp/psk`、`/tmp/pw`
  （guest sudo 密碼）要重新餵。
- **客機只拿到 `169.254.x.x` 時先查 AP 的 DHCP，不要先怪驅動。** 測試 AP 就是本機 `wlp9s0`
  （hostapd `/tmp/hostapd-psk.conf`），DHCP 由手動啟動的 dnsmasq 提供；它被 SIGTERM 過一次之後
  guest 就只剩 link-local，而 ping 閘道（192.168.77.1）照樣通。重啟：
  `sudo dnsmasq --conf-file=/tmp/dnsmasq-qca.conf`（`interface=wlp9s0`、`dhcp-range=192.168.77.50-150`、
  `port=0`、router 192.168.77.1、DNS 1.1.1.1）。判準：`ss -lunp | grep :67` 有東西、guest
  `ipconfig getsummary en1` 的 State 變 `BOUND`。
- **Acer 主機根分割區滿了會讓 VM 直接 `paused (io-error)`**（症狀：ssh 全部 `banner exchange`
  timeout、build 出現 `IO failure on output stream`／rename 失敗）。查法：
  `printf "info status\nquit\n" | socat - UNIX-CONNECT:/tmp/ventura-vm.mon`。
  2026-11-29 就是 `/var/log/syslog` 8 GB + journal 4 GB 撐爆 114 GB 根分割區，
  `truncate -s 0 /var/log/syslog` + `journalctl --vacuum-size=300M` 清出 14 GB。
- **guest 的 ssh 會在某些 Wi-Fi 操作後打不通**（`banner exchange` timeout，但 serial 還在長、
  qemu 還活著）：先看 `/tmp/ventura-vm.serial` 是不是被 airportd 的 `newUserClient`／`SCAN_RESULT`
  洗版，再決定要不要直接重開 VM（`pkill qemu-system-x86_64` → `boot_vm.sh`）。不要一直重試 ssh。
- **`ctlrestart status` 會斷線**：control client 一關閉就走 `controlAction(input==nullptr)` 的
  disconnect 路徑，測試時不要先跑 `status`（會把連線拆掉、偶爾卡在 `disconnect-ce-state`）。
- **VM 的 `nvram boot-args` 不會跨重開機保留**：`ath10kpub=1`、`ath10kinjectstop=…` 這類開機參數寫了
  也沒用（下次開機就回預設）。要用 boot-arg 做的實驗請改成 runtime 觸發（例如 AthControl 操作）。
- **PSK 只用 stdin 管線傳**，不要寫進命令列或貼進聊天（本檔不記任何憑證值）。
- **部署後至少等 150 秒**再讀屬性，否則會讀到開機中途的暫態（曾誤判成 `disabled` / `legacy`）。
- **`s.phyReason` 會被後面的 `ht-common-capabilities` 覆蓋**，想診斷 40 MHz 閘門要另開屬性。
- **改 build 後先 `kmutil showloaded | grep Ath10k` 確認載入**，再解讀行為。
- **吞吐量單次不可信**（同一條線 45–88 Mbps 都出現過），要取多次。

---

## 3.5 airportd 原生關聯（v318 起為預設；`ath10knative=0` / `ath10knoauto=0` 可還原舊行為）

- v318：不需任何 boot-arg。watchdog 只在開機後 90 s 內 airportd 沒送 ASSOCIATE 才接手（`ath10knoauto=1` 永不接手）。
- v318 重測：開機後 `AssocWho=airportd`、connected-wpa2、ping 4/4；`Apple80211GetVirtualIfListCopy` 仍 `ifCount[0]`（原生 join 沒改變這道牆）。

- airportd 的 `ASSOCIATE` 帶 `keylen=32 cipher=6(PMK) rsnlen=22`；驅動直接用該 PMK 做 4-way（`Ath10kAssocKeyKind=airportd-pmk`）。
- 實測：`Ath10kAssocWho=pid=216 name=airportd`、`Ath10kAssocKick=airportd-native`、`connected-wpa2`、ping 4/4，兩次讀值間隔 ≥30 s。
- v314 的「握手後資料送不出去」是測試 AP 的 192.168.77.1 位址掉了（NM 重啟後換成家用網段、dnsmasq `no address range`），**不是驅動問題**；
  該結論作廢（superseded）。重啟 `qca-test-ap` 後要確認 `ip -4 addr show wlp9s0` 有 192.168.77.1/24。
- `PE_parse_boot_argn` 的緩衝若 ≤8 bytes 會被當數字解析：字串比較失敗（v315/v316 的 `nat[0]=='1'` 就是這樣沒生效），要用 UInt32。
- 需要 `ath10knoauto=1` 讓 watchdog 不搶先連線（否則開機時 watchdog 先 join，`AssocWho=kernel_task`）。
- 未解：`networksetup -setairportnetwork` 回 `-3900`（CLI 端，連線之後仍會成功）；`Transmit Rate` 仍 0。

## 3.6 5 GHz（v328 打通；VHT80-1SS）

- **根因是我們自己的呼叫順序錯**：Ventura 路徑呼叫 `buildWMIScan(..., kWMIScanAirportdDwellMs)` 時，`110` 落在
  `requested`（頻道 slot 位元遮罩）參數而不是 dwell → 實際只掃遮罩 bit 1–6 的五個 2.4 GHz 頻道（`VisitedMask=110`），
  5G 從來沒進過掃描（`Ath10kScanSentCount=38` 只是 regulatory 過濾後的數字，不是真正送出的）。
  修法：明確傳 `(dwell, ~0ULL)`。（v321 把 dwell 改 200 的「退步」其實是遮罩變成 200，不是 dwell 的問題。）
- 診斷：`Ath10kWMIScanEvTrace`（韌體事件類型:頻率依序）、`Ath10kScanSentFreqs`、`Ath10kScanRegAllowed`（5G*1000+2.4G）、
  boot-arg `ath10kscanband=5|2` 只掃單一頻段（用完請移除）。
- 實測（測試 AP：TW ch36 VHT80，`hostapd.5g.conf`）：`ConnectionPHY=VHT80-1SS`、`Ath10kConnectionChannel=36`、
  hostapd 端 tx 390 Mbit/s VHT-MCS9 80MHz、`APPLE80211_IOC_RATE=324`；
  吞吐（AP HTTP、`curl --interface en1`、3 次）**29.1–30.7 MB/s ≈ 233–245 Mbps**；間隔 30 s 兩次讀值皆 connected-wpa2、ping 4/4。
- 測 5G 前提：Acer 本機 `iw reg set TW`；AP 設定備份在 `/etc/qca-test-ap/hostapd.{2g,5g}.conf`。

## 4. 還沒解決的（下一個 session 的主線）

### 4.1 airportd 自己那條 4-way 關聯（本輪已量到牆在哪，不是猜的）
- 現況：join 由 watchdog 完成，`Ath10kAssocWho=kernel_task`（那是「在 work loop 上記錄」造成，
  不代表 airportd 沒敲門）；UI 的 `Transmit Rate` / `MCS Index` 仍是 0。
- **本輪量到**：`system_profiler SPAirPortDataType` 期間 airportd（pid 171）只問 `g9`(BSSID)、
  `g1`(SSID)、`g11`(SCAN_RESULT)，卻在 log 留
  `Apple80211GetVirtualIfListCopy: exit -3903/0xfffff0c1, ifCount[0]`
  —— airportd 自己那份虛擬介面清單是空的，所以 rate/MCS 這類「per-vif」getter 根本不會送到驅動。
- driver 端這幾條已經是好答案（見 §6.70）：`Ath10kReply8="len=0 hex=01 00 00 00 04 …"`（130＝65 Mbps）、
  `Ath10kReply57=… 07 …`（MCS 7）、PHY Mode 也已經讓 UI 顯示 `802.11n`。
- **還缺的**：讓 airportd 的清單裡有我們的 vif（`Apple80211GetVirtualIfListCopy`）。這條就是
  `useAppleRSNSupplicant=false` 的同一個牆（舊 in-kernel RSN supplicant class 在 13.7 綁不到，
  HANDOFF §6.27），之前硬走 `prepareBSDInterface` 會 panic。
- **驗收（現況）**：`ifCount[0]` → 改成 ≥1 且 `Transmit Rate` / `MCS Index` 非 0。在此之前不要
  再重挖「driver 回錯值」，driver 已經回對了。

### 4.2 PHY / 速率回報（已結案：不是低估，是本來的量法錯了）
- **實測**：AP 本機開 HTTP server，guest `curl --interface en1` 抓 64 MiB，三次
  5,841,705 / 5,899,996 / 5,902,594 B/s → **46.7–47.2 Mbps**，與 `HT20-1SS` 的 72 Mbps 上限相符。
- 舊的 84–88 Mbps 是 `curl` 沒綁 en1、走 en0（VM NAT）量到的，**作廢**；`Ath10kConnectionPHY`
  與 `APPLE80211_IOC_RATE`（65 Mbps）沒有低估。
- 教訓：**驗 Wi-Fi 吞吐一定要從 AP 自己或 LAN 內取，且 `--interface en1`**；對外網站會有
  Cloudflare 403／走錯路由兩種假訊號。

### 4.3 進階功能（依價值排序）
- 5 GHz / VHT80（需 hostapd 開 5 GHz AP；Acer 主機沒有 Wi-Fi，要外接 AP 或改用支援 5 GHz 的測試 AP）
- 漫遊（`ROAM_PROFILE` 已接受請求）、PMF、AWDL/AirDrop

### 4.4 runtime teardown 之後的自動重啟（v300 已打通）
- 現況：teardown（firmware／disconnect 逾時等）→ `endWMIRuntime()` 直接請求 sleep/wake rematch
  （預設開，`ath10krtrestart=0` 可關），5 分鐘內最多 3 次（`Ath10kRuntimeRestarts`、`rate-limited`）。
- 已量測可用的完整鏈路（`sudo /tmp/ctlrestart restart`，連跑兩次都成功）：terminate → 新實例
  re-probe（`Ath10kCreateIfaceCalls` 2→3）→ 重新發佈 en1 → `connected-wpa2` + 192.168.77.84
  → `ping -S 192.168.77.84 1.1.1.1` 2/2 7–19 ms。
- 三個要記住的雷（都已修）：
  1. **HTT RX pool 是一整塊 2 MiB 連續實體記憶體**，rematch 後配不出來
     （`Ath10kHTTRxPoolFailure="contiguous-descriptor-allocation"`）→ 直接死在 `htt-rx-allocation`。
     現在退回 per-buffer（`Ath10kHTTRxPoolMode="split"`）；ring 本來就是一個 buffer 一個 32-bit 位址。
  2. **介面指標存在 file-static**，會跨 terminate 活著 → 新實例收養死掉的介面、把 controller ivar
     標成 installed、再也不發佈 BSD unit（en1 消失）。`stop()` 現在會清掉
     （`venturaForgetPublishedInterface`）。
  3. **app restart 太晚才設 `_reprobeRequested`**，加上新的 stop 復原 hook 會造成兩次 terminate
     互撞 → 卡在 `suspended-quiesced`（實測）。現在先 latch 意圖，hook 看到已請求就跳過。
- 還沒做：真正的 firmware 故障（不是人為 restart）走 hook 那條還沒有實測案例；機制與上面量到的
  是同一條，但沒被自然觸發過。

---

## 5. 檔案地圖與執行指令

| 路徑 | 用途 |
|---|---|
| `src/kext/Ath10kPCIDevice.cpp` | 裝置生命週期、`serviceRuntime()`（每秒 tick，含 join retry 踢點）、`radio-build` 迴圈 |
| `src/kext/ventura/Ath10kVentura.cpp` | IOC dispatch、caps、掃描游標、事件、watchdog（`runVenturaAutoJoin`）、TX 功率夾鉗 |
| `src/kext/ventura/Ath10kVenturaInterface.cpp` | vif 介面、`newUserClient` 內 `createEventPipe` |
| `src/kext/Ath10kRegulatory.hpp` | `ceilingHalfDbm`（韌體參數，≤20）與 `powerCeilingHalfDbm`（我們的夾鉗） |
| `src/kext/Ath10kWMI.hpp` | `buildWMIRadio` / `buildWMIRegdomain` TLV 與驗證 |
| `src/kext/Ath10kNetwork.cpp` | `networkLink()`、速率計算、`Ath10kChannelPolicy` |
| `docs/HANDOFF.md` | 逐輪實驗紀錄 §6.x（沿革） |
| `tools/ctlrestart.c` | guest 內編譯後可對 controller 下 AthControl 指令（`status`／`restart`），用來重現 rematch |
| `~/qca-tools/{pull_v.sh,deploy.sh,boot_vm.sh,dm_map.sh,vfio_bind.sh}` | 主機側工具（`pull_v.sh NN` 需帶版本號） |

```bash
# 建置（本機 → Acer → guest 內編譯）
bash ~/.hermes/cache/scratch/build_v.sh

# 拉版本 + 部署（一定要分開兩次 ssh，deploy 需要 sudo 密碼走 stdin）
ssh 100.64.0.152 'bash ~/qca-tools/pull_v.sh 293'
cat ~/sudo.pwd | ssh 100.64.0.152 'bash ~/qca-tools/deploy.sh /tmp/vk293'

# 主機重開後
cat ~/sudo.pwd | ssh 100.64.0.152 'bash ~/qca-tools/dm_map.sh'
cat ~/sudo.pwd | ssh 100.64.0.152 'bash ~/qca-tools/vfio_bind.sh'
cat ~/sudo.pwd | ssh 100.64.0.152 'bash ~/qca-tools/boot_vm.sh'

# 讀狀態（guest 內）
ioreg -l -w0 -c Ath10kPCIDevice | grep -E 'Ath10k(WMIRuntimeStatus|ConnectionState|ConnectionPHY|TxPowerApplied|AutoJoinRuns)'
```

---

## 6. 建議技能（下一個 session 先載入）

- `qca6174-native-wifi` — 本專案的完整背景、反組譯筆記、既有陷阱
- `handoff` — 交接待寫時
- `systematic-debugging` — 遇到「改了 A 壞了 B」時先確認欄位是否一物多用
