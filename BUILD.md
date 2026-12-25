# V2.2 RC13 · 构建和验证 / Build and validation

[简体中文](README.md) · [English](README.en.md)

本仓库保留实机验收的原文件和 RC13 标识。没有把 RC13 改名为正式版。上板测试使用本型号的一台主板，与模拟测试分开。未公开账号、设备地址、会话、远程画面或用户的验收包。

The published image keeps the original RC13 build identifier and bytes. Results below cover one X99-WS/IPMI. Lab checks and live observations are separate. Device addresses, credentials, session data, console captures and personal test archives are excluded.

| 实机项目 / Hardware check | 结果 / Result |
|---|---|
| About | 2.2 RC13 · `22r13-04afdfa6441b` |
| 普通刷新、强制刷新 / Reload, hard reload | 906 ms / 956 ms. Existing login retained |
| 双击注销 / Double click Logout | One logout request. A separate browser saw Web sessions fall from 2 to 1 within 7.1 s |
| 首次预览 / First view-only preview | 3/3 on first WS. First frame after 1.339, 1.324 and 1.327 s |
| 连接时长 / Observed streaming windows | 915.3 s, 75.4 s, 75.4 s. No disconnect. Three KVM slots returned to baseline in sequence |
| 权限复核 / Permission reviews | 15 + 1 + 1 successful. First connection mean interval 60.07 s |
| 网络 / Network | HTTP 80 and WS 17578 worked. Web 443 and WSS 17579 refused connections on this path |

第三轮有约 11 秒计数未变化，连接仍在，之后继续更新。未保存主机画面，无法判断当时是否为静止画面。手机使用浏览器模拟视口。844 和 768 像素宽时 Disconnect / Close 高 28 px、间距 7 px，较竖屏紧凑。未做断电破坏、主动撤权、并发 KVM、长时间无人值守或全部外部服务测试。

During the third run, video counters were flat for about 11 s and then progressed on the same connection. No recording was retained, so a static screen cannot be distinguished from a pause. Mobile layout was tested with simulated viewports. At widths of 844 and 768 CSS pixels, Disconnect and Close were 28 px tall, 7 px apart. Destructive recovery, live permission revocation, concurrent KVM, unattended endurance and every external service have not been tested.

## 离线复现 / Offline reproduction

`dev/` 和 `src/` 中的脚本从指定的完整 RC12 HTTP 镜像重建 RC13。请自行提供下列 SHA-256 的 RC12 发布文件，不能使用带有个人配置的闪存备份。此处只提供增量构建工具、相关代码和验证程序，没有完整的华硕固件 SDK。无需自行构建即可使用已发布的 .ima。

The reproducible step starts with the complete RC12 HTTP **release image**. Supply it separately, never a device dump. The scripts rebuild RC13's Web changes. They do not compile a full vendor SDK or rebuild the entire firmware from stock. A matching release file can be used directly.

RC12 SHA-256 · `8fe7bc9ea6f25acbea54dce200ce46f1d67a141296b6b7bcbcad3d8f54af7eba`

Linux, Python 3.12, zlib 1.4, C compiler and zlib development headers. Run in the repository root with assertions enabled. Different compression libraries may change bytes.

```sh
set -eu
old=/absolute/path/to/X99WS161-ASMB12-V2.2-RC12-HTTP.ima
new=X99WS161-ASMB12-V2.2-RC13-HTTP.ima
temp=$(mktemp -d)
sha256sum -c SHA256SUMS
python3 dev/build.py "$old" --check "$new" > "$temp/build.json"
cmp evidence/build.json "$temp/build.json"
python3 verify/release13.py "$old" "$new"
cc -O2 verify/readback.c -lz -o "$temp/check"
"$temp/check" "$new"
```

- [模块对照 / Section comparison](verify/sections.py) · `python3 verify/sections.py /path/to/original/X99WS161.ima "$new"` verifies the stock and modified hashes, checks both filesystems and reconstructs the file in memory. It cannot establish what is currently installed or test the uploader.
- [板载服务 / On-board bridge](src/board/) · RC12 and RC13 contain the same bridge binary, SHA-256 `049dbe24de6d0f819fce6c3b7545cbb83b3f0c717caf9173d834b2c669d68444`. The source snapshot is for review. The fan editor is included alongside it. These files are not standalone network services for a PC.
- [控制台 / Console](src/console/) · An exact copy of the main console page and the readable worker extracted from it. The ASPEED-derived decoder carries [MPL 2.0](Notices/ASPEED-MPL-2.0.txt). The worker includes buffer bounds handling and integration code. See [third-party notices](Notices/) for other components. Vendor and third-party rights remain with their respective owners.
