# macOS 26 (Tahoe) port

Build with

    make NATIVE=1 TAHOE=1 kext

Developed and tested on one machine only: macOS 26.7.3 (25G342), Z170, QCA6174
hw3.2 subsystem `1043:86cd`. The native path depends on private IO80211Family
interfaces of this release and may break with any update.

Works: boot-time auto-join, 2.4 GHz and 5 GHz (WPA2, VHT80), sleep/wake with
automatic rejoin. Not implemented: WPA3. Not tested: DFS channels, other macOS
26 releases, other boards.

## Sleep and wake

The firmware is rebuilt behind the existing IO80211 interface
(`Ath10kPCIDevice::resumeInPlace`). Terminating the driver instead leaves
airportd holding a user client of the dead interface.

1. `DriverAvailable` with available=0, then `ResetInterface` 0. The order
   matters: a reset on its own halts WCL's scan manager until WiFi is toggled.
2. Rebuild DMA, firmware and radio state, skipping the boot-time channel sweep.
3. When the radio is idle: `ResetInterface` 1, then `DriverAvailable` with
   available=1. WCL replays awake and power-on, and airportd auto-joins because
   it saw unavailable change to available.

The power query is answered throughout; airportd reads an error as "WiFi off"
and cancels auto-join.

## Boot-args

| Argument | Effect |
| --- | --- |
| `-ath10koff` (or `-x`) | do not start |
| `-ath10knowake` | no recovery after wake |
| `-ath10krematch` | recover by terminate/rematch instead |
