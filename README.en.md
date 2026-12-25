# ASUS X99-WS/IPMI · Browser remote console

[简体中文](README.md) · **English** · [Installation](#install-from-the-bmc-web-page) · [Recovery](#recovery-without-a-programmer) · [PCIe bifurcation BIOS](https://github.com/DeakeyTan/ASUS-X99-WS-IPMI-Mod-Bios)

**ASMB12-iKVM V2.2 RC13 · HTTP prerelease** | ASUS X99-WS/IPMI onboard **ASMB8 / AST2400** | Based on ASUS 1.16.1

Use a browser to watch POST, enter BIOS or operate the keyboard and mouse when the OS will not start. No Java runtime, external relay or host software is required. The management page and power controls remain available when the host is off, provided the BMC has standby power and network access. With no host video signal, the console may have to wait for power-on.

**ASMB12-iKVM is the community UI name.** This file targets the ASMB8 on the X99-WS/IPMI only. Do not use it on actual ASMB12 hardware, another AST2400 board, the host BIOS or USB BIOS Flashback. The modified BIOS is optional.

> [!CAUTION]
> **Plain HTTP and WS only.** Credentials, sessions, video and input may be observed or altered in transit. Use an isolated, trusted wired management network and restrict clients. Never forward the ports to the Internet or a general user network. Protect the link between the VPN exit and the BMC too. Keep stock firmware if you need HTTPS or WSS, or cannot isolate the network. A failed update may need professional repair. Arrange local access before flashing.

## What changed

| Feature | How it works |
|---|---|
| HTML5 KVM | From Dashboard or Remote Control, choose **View only** for a passive preview or **Control KVM** for input. Focus the console to control the host. Esc releases input. Full screen, key combinations and connection details are available |
| Login and logout | Reloading rechecks the existing session and role and returns to Dashboard. Repeated Logout clicks share a single request. Other management tabs in the same browser check the logout state. Click **Logout** when done. Closing a tab may leave a session active |
| Permission checks | The old fixed 10-minute video limit is gone. The console rechecks the session and privileges about every 60 seconds. BMC session expiry and access limits still apply |
| Management UI | Updated navigation, dashboard, sensors, logs, contextual help and update pages. The console is in English. Narrow portrait layouts keep connection status and resolution visible. The console uses the current management address |
| Sensor trends | Compare manual samples from the last 30 minutes. This does not continuously log readings on the BMC |
| Fan alarms | Under Sensor, select a writable fan and open Fan thresholds. Check current speed and limits. Presets are drafts until you select Apply and confirm. This changes alarm limits, leaving fan speed control to the original firmware. Measure stable low speed first and keep stall detection effective |
| Protocols and limits | Web uses HTTP 80 by default and KVM uses WS 17578. Web HTTPS 443, WSS 17579 and Web certificate settings are disabled. Separate CIM and LDAP components remain, with limited testing of external configurations. Local ISO mounting from a browser and HTML5 SOL are not included |

## Screenshots

| Dashboard | Settings |
|:---:|:---:|
| [![Dashboard with host status, sensor readings and KVM controls](docs/images/dashboard.png)](docs/images/dashboard.png) | [![Settings search and configuration categories](docs/images/settings.png)](docs/images/settings.png) |

Click either image to enlarge it. The current release no longer includes the SSL tile shown here.

## Download and verify

[Download X99WS161-ASMB12-V2.2-RC13-HTTP.ima](https://github.com/DeakeyTan/ASUS-X99-WS-IPMI-Mod-BMC/raw/refs/heads/main/X99WS161-ASMB12-V2.2-RC13-HTTP.ima) · [File page](X99WS161-ASMB12-V2.2-RC13-HTTP.ima) · [SHA256SUMS](SHA256SUMS) · [ASUS 1.16.1 recovery package](https://dlcdnets.asus.com/pub/ASUS/server/accessory/ASMB8/ASMB8_FW1161_X99-WS_IPMI.zip)

| File | Size and SHA-256 |
|---|---|
| Modified .ima | 33,554,432 bytes · `7c3f4d19e7754ccf3df75468baccfb4ea2ce0aa582e1acd6675e3d70b2a76a29` |
| Original AST2400/X99WS161.ima | 33,554,432 bytes · `13a1ae69ed8a824cf5e1597a53ac0dd540ecaffd077b861b1d39e3fcfe71c258` |

Run the appropriate command in your download folder. Compare the whole digest. Stop on any mismatch. Do not upload a ZIP, HTML page or source archive.

```sh
# macOS
shasum -a 256 X99WS161-ASMB12-V2.2-RC13-HTTP.ima
# Linux
sha256sum X99WS161-ASMB12-V2.2-RC13-HTTP.ima
# Windows PowerShell
Get-FileHash .\X99WS161-ASMB12-V2.2-RC13-HTTP.ima -Algorithm SHA256
```

## Install from the BMC web page

1. **Plan recovery.** Download and extract the stock package. Save the entire AST2400 folder separately. Confirm local boot and a usable DOS USB boot path. Record management MAC, IP, ports, DHCP, accounts and custom settings. Back up your configuration. Change any default password over a protected connection first. Prefer the dedicated DMLAN3 port. Use reliable power and prevent the management computer from sleeping.
2. **Check compatibility.** Sign in at `http://<management-IP>/` in a fresh window. Resolve HTTP redirects to HTTPS, disabled HTTP or failed login before upgrading. This build expects the original KVM service active on internal port 7578 with Single Port Application and KVM Encryption off. Allow the management browser to reach TCP 80 and 17578. Do not expose the native KVM port to the Internet.
3. **Select the file.** Close KVM, virtual media and other management windows. Open the BMC's **Firmware Update** page. Enable **Preserve all Configuration**. Only when ready, select **Enter Update Mode**, choose this release's .ima and click **Upload**. Wait for verification and the section list.
4. **Choose sections by your installed version.** Follow the table below. Leave **boot, osimage, Full Flash and Version Compare Flash** unchecked. Identical section versions are possible. If verification fails, sections cannot be selected, the model differs or the baseline is unclear, do not select Proceed.
5. **Write.** Recheck the choices, click **Proceed** and confirm. Keep power and network stable. Do not refresh, close the tab, let the computer sleep or force a reset. Wait for completion, automatic BMC restart and service recovery. The management connection will drop. A reset page alone does not prove success.
6. **Verify.** Close old windows and use a new private window over HTTP. If the IP changed, check DHCP by MAC address. About should show both Installed and Loaded as `22r13-04afdfa6441b` and the UI as `2.2 RC13`. The underlying revision may still show 1.16. With the host on, open View only and check Connection details for two permission reviews over at least 135 seconds. Disconnect, close and log out.

| Installed baseline | Select | Evidence |
|---|---|---|
| Exact ASUS X99WS161 1.16.1 listed above | **root + www + ast2400e** | Section replacement reproduces the target byte for byte offline. A direct stock-to-RC13 upgrade has not been tested separately on hardware |
| Complete RC12 HTTP, build 22r12-2acd7c1fd010, with confirmed RC12 root | **www + ast2400e** | The root is identical. Updating only one of the two sections leaves the image checksum inconsistent |
| Other version, mixed sections or uncertain baseline | **Stop and identify the baseline** | About identifies the UI only. Do not guess which sections to write |

## Recovery without a programmer

**Determine whether a write could be in progress.** If you selected Proceed, saw erase/write progress or are unsure, keep power on. Do not reset, unplug or start a second updater. A timeout, a sleeping client or a lost connection cannot tell you that writing has stopped.

| Situation | First action |
|---|---|
| Old UI, blank screen or HTTPS unavailable | Explicitly enter the HTTP URL. Check the IP, port, forced HTTPS and browser cache. Use a clean browser profile to check About. Closed 443 and 17579 are expected |
| The management page works but KVM is blank | Confirm host power and onboard VGA output. Allow pop-ups. Check KVM privileges, service status, the 7578 settings and access to 17578. Output from a separate GPU may not be captured |
| Entered update mode without uploading, or verification failed before any write | Prefer Cancel or the reset offered by the original error dialog. If the page is unreachable, IPMI works and no write is active, the management controller reset below may help |
| Web works and you want stock back | For the same verified baseline, upload the official `X99WS161.ima`, preserve configuration and select **root + www + ast2400e** using the section procedure above. Stop on failed verification. Recheck networking, accounts and the stock Java console after recovery |
| No web access, but the host boots and local KCS responds | Try the stock DOS procedure below. USB BIOS Flashback updates the host BIOS only |

**Restart the management controller only.** After confirming no write is active, replace the placeholders below and enter the password interactively. Check that the first command identifies the correct device. The second interrupts management sessions. Wait several minutes before checking again. Avoid repeated resets. This neither restores factory settings nor repairs a corrupt firmware image.

```sh
ipmitool -I lanplus -H BMC_IP -U USERNAME -a mc info
ipmitool -I lanplus -H BMC_IP -U USERNAME -a mc reset cold
```

**Local DOS / KCS rollback.** KCS is a local channel between the host and management controller. It may still work without a web page or network. This procedure follows the board-specific ASUS package. It has not been tested by deliberately damaging a device.

1. Prepare a bootable DOS or FreeDOS USB drive. Copy the entire original `AST2400` folder onto it, keeping all filenames intact. Confirm it contains the original `X99WS161.ima`. Do not substitute the mod.
2. Attach a monitor and keyboard to the X99-WS/IPMI itself. Select the legacy USB boot entry. Record existing settings if CSM must be enabled temporarily. Boot into actual DOS, switch to the USB drive and change to the `AST2400` directory. Run `FLASH1.BAT`. Do not run it in a Windows command window or on the management computer.
3. In this package FLASH1 checks the BIOS, then calls Yaflash over KCS with configuration preservation requested. Do not force a write if the check fails, the BMC is unreachable or the utility reports an error. Do not substitute FLASH2, which forces a boot section update. Read the full utility output. Allow the script delay and BMC initialization to finish. Check the device, network and login, then restore any temporary boot settings.

If the host cannot boot, KCS is down, the boot section is damaged or the tool refuses the image, software recovery may be unavailable. Stop repeated attempts and seek board service or use an appropriate external programmer. Clearing event logs, clearing host CMOS and repeated power cuts cannot restore a BMC image.

[Hardware results and build notes](BUILD.md) · [ASUS ASMB8 manual](https://dlcdnet.asus.com/pub/ASUS/server/accessory/ASMB8/E10970_ASMB8-iKVM_UM_V2_WEB.pdf) · [ASUS DOS update guide](https://rog.asus.com/support/faq/1047906/) · [Third-party notices](Notices/)
