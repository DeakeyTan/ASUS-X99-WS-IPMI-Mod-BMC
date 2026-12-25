# ASUS X99-WS/IPMI · 浏览器远程控制

**简体中文** · [English](README.en.md) · [刷写](#从-bmc-网页刷写) · [恢复](#无编程器恢复) · [PCIe 拆分 BIOS](https://github.com/DeakeyTan/ASUS-X99-WS-IPMI-Mod-Bios)

**ASMB12-iKVM V2.2 RC13 · HTTP 预发布版**　|　ASUS X99-WS/IPMI 板载 **ASMB8 / AST2400**　|　基于原厂 1.16.1

用浏览器打开主板管理地址，就能看开机画面、进入 BIOS，或在操作系统无法启动时使用键盘和鼠标。无需 Java、外部转发服务器或主机软件。主机关机时，只要主板有待机电源、BMC 网络可达，仍能使用管理页和电源控制。主机没有视频信号时，控制台需要等开机才会有画面。

**ASMB12-iKVM 是社区界面名称。** 本文件仅供 X99-WS/IPMI 的 ASMB8 使用。请勿刷入真正的 ASMB12、其他 AST2400 主板、主机 BIOS 或 USB BIOS Flashback。使用本项目不需要修改主板 BIOS。

> [!CAUTION]
> **本版只提供明文 HTTP 和 WS。** 登录凭据、会话、画面和键鼠数据可能被监听或篡改。仅适合隔离且可信的有线管理网络，限制访问来源，不要映射到公网或普通用户网。使用 VPN 时也要保护出口到 BMC 这一段。需要 HTTPS、WSS 或无法隔离网络时，请保留原厂版本。刷写失败可能需要专业维修，只有远程访问条件时不建议操作。

## 改了什么

| 功能 | 使用方法及范围 |
|---|---|
| HTML5 KVM | Dashboard 或 Remote Control → **View only** 只看画面，**Control KVM** 允许键鼠输入。切到控制台并取得焦点后操作，Esc 释放输入。支持全屏、常用组合键和连接详情 |
| 登录和退出 | 有效会话刷新后重新核对身份和角色，回到 Dashboard。避免连续点击重复注销，同一浏览器的其他管理标签会检查退出状态。用完点 **Logout**，仅关标签可能保留会话 |
| 权限复核 | 取消早期版本固定的 10 分钟视频期限，连接期间约每 60 秒复核登录及权限。BMC 会话超时和权限限制仍有效 |
| 网页和手机 | 重排导航、仪表盘、传感器、事件日志、帮助和升级页面。控制台使用英文。手机竖屏保留连接状态和分辨率。管理 IP 取自当前访问地址 |
| 传感器趋势 | 查看近 30 分钟内手动采样的读数变化。用来比较负载前后的温度或转速，不会在 BMC 上持续记录历史 |
| 风扇告警 | Sensor → 选择可写的风扇传感器 → Fan thresholds。先显示当前转速和下限，预设只改草稿，Apply 并确认后才写入。调整的是告警门槛，原厂调速逻辑保留。先测最低稳定转速，不能为了消除告警而掩盖停转 |
| 协议与限制 | Web 默认 HTTP 80，KVM 使用 WS 17578。Web HTTPS 443、WSS 17579 和 Web 证书设置已停用。保留独立 CIM / LDAP 所需组件，未验证每种外部配置。没有浏览器本地 ISO 挂载或 HTML5 SOL |

## 界面截图

| 仪表盘 · Dashboard | 设置 · Settings |
|:---:|:---:|
| [![仪表盘上的主机状态、传感器和 KVM 入口](docs/images/dashboard.png)](docs/images/dashboard.png) | [![设置页的搜索框和分类入口](docs/images/settings.png)](docs/images/settings.png) |

点击图片可放大。图中的 SSL 入口在当前版本中已移除。

## 下载与校验

[下载 X99WS161-ASMB12-V2.2-RC13-HTTP.ima](https://github.com/DeakeyTan/ASUS-X99-WS-IPMI-Mod-BMC/raw/refs/heads/main/X99WS161-ASMB12-V2.2-RC13-HTTP.ima) · [仓库文件](X99WS161-ASMB12-V2.2-RC13-HTTP.ima) · [SHA256SUMS](SHA256SUMS) · [华硕原厂 1.16.1 恢复包](https://dlcdnets.asus.com/pub/ASUS/server/accessory/ASMB8/ASMB8_FW1161_X99-WS_IPMI.zip)

| 文件 | 大小及 SHA-256 |
|---|---|
| 本版 .ima | 33,554,432 字节 · `7c3f4d19e7754ccf3df75468baccfb4ea2ce0aa582e1acd6675e3d70b2a76a29` |
| 原厂包中 AST2400/X99WS161.ima | 33,554,432 字节 · `13a1ae69ed8a824cf5e1597a53ac0dd540ecaffd077b861b1d39e3fcfe71c258` |

在下载目录中执行下列命令之一。核对完整结果，不匹配立即停止。请勿上传 ZIP、HTML 页面或源码包。

```sh
# macOS
shasum -a 256 X99WS161-ASMB12-V2.2-RC13-HTTP.ima
# Linux
sha256sum X99WS161-ASMB12-V2.2-RC13-HTTP.ima
# Windows PowerShell
Get-FileHash .\X99WS161-ASMB12-V2.2-RC13-HTTP.ima -Algorithm SHA256
```

## 从 BMC 网页刷写

1. **先验证能退回。** 下载并解压华硕原厂包，单独保存整个 AST2400 目录。确认主机能本地开机，必要时能从 DOS U 盘启动。记录管理口 MAC、IP、端口、DHCP、账号和自定义配置，备份设置。先在受保护环境中更换默认密码，使用独立管理网口 DMLAN3。准备稳定供电，防止管理电脑休眠。
2. **确认兼容性。** 在新窗口使用 `http://<管理IP>/` 登录。如果强制跳转 HTTPS、HTTP 已关闭或无法重新登录，先解决再升级。本版要求原厂 KVM 服务启用，内部端口 7578，Single Port Application 与 KVM Encryption 关闭。检查管理网允许浏览器访问 TCP 80 和 17578。不要把原厂 7578 直接暴露给外网。
3. **选择镜像。** 关闭 KVM、虚拟介质和多余管理窗口，登录 BMC → **Firmware Update**。勾选 **Preserve all Configuration** 保留配置。准备好文件后再点 **Enter Update Mode**，按页面提示选择本版 .ima 并 **Upload**。等待校验及模块列表。
4. **根据当前版本选模块。** 只按下表勾选。不要选 **boot、osimage、Full Flash、Version Compare Flash**。模块版本全相同也有可能，不能靠版本自动比较。无法选全、型号不符、校验失败或不确定来源时不要点 Proceed。
5. **写入。** 核对后点 **Proceed** 并确认。保持供电和网络，不刷新、不关页、不休眠、不强制复位。等待进度结束、BMC 自行重启、服务恢复。管理连接会中断。仅看到复位页无法证明写入成功。
6. **验收。** 关闭旧窗口，在新的隐私窗口以 HTTP 访问。地址变动时按管理 MAC 查 DHCP 租约。About 的 Installed 与 Loaded 应同时显示 `22r13-04afdfa6441b`，界面显示 `2.2 RC13`。底层仍可显示 1.16。用 View only 观察已开机主机，打开 Connection details，等待至少 135 秒核对两次权限复核。断开、关窗并 Logout。

| 当前安装的版本 | 选择的模块 | 依据 |
|---|---|---|
| 本页列出的华硕原厂 X99WS161 1.16.1 | **root + www + ast2400e** | 原版与目标镜像离线逐字节比对。该直升路径未单独实机验证 |
| 已完整安装 RC12 HTTP，构建号 22r12-2acd7c1fd010，确认 root 也已刷入 | **www + ast2400e** | root 与 RC13 相同。只刷其中一项会导致整包校验不一致 |
| 其他版本、混刷或基线不明 | **先停止** | About 只能证明网页版本。请先确认固件来源和完整基线，不要猜选模块 |

## 无编程器恢复

**先区分写入阶段。** 若已经点过 Proceed、看到擦写进度或无法判断是否在写，保持供电，禁止复位、断电或启动第二个更新工具。浏览器休眠、超时或掉线不能证明写入已停止。

| 情况 | 先做什么 |
|---|---|
| 页面显示旧版、白屏或 HTTPS 打不开 | 显式输入 HTTP 地址，检查 IP、端口、自动 HTTPS 和浏览器缓存。用全新浏览器配置核对 About。443 和 17579 关闭是预期行为 |
| 管理页正常，KVM 没有画面 | 确认主机已开机且板载 VGA 有输出，允许弹窗，核对 KVM 权限、服务、7578 模式及 17578 网络连通性。独立显卡输出不一定会被捕获 |
| 仅进入升级模式，未上传，或上传校验失败且明确尚未开始写入 | 优先使用原厂页面的 Cancel 或错误提示提供的 BMC 复位。若网页失联、已确认无写入且 IPMI 仍可用，才可按下述说明尝试重启 BMC |
| 网页仍可登录，希望退回原厂 | 对照同一原厂基线，上传原厂 `X99WS161.ima`，按上面的分区流程选择 **root + www + ast2400e** 并保留配置。校验不通过就停止。恢复后重新检查账号、网络和原厂 Java 控制台 |
| 网页失联，主机能启动且本地 KCS 仍响应 | 使用下方原厂 DOS 方案。USB BIOS Flashback 只能恢复主板 BIOS，不能重写 BMC |

**只重启管理控制器。** 仅在确认没有写入时，从有 ipmitool 的管理电脑执行以下命令。替换地址和账号，密码交互输入。先确认设备信息属于目标主板。第二条会中断管理会话，等待数分钟再检查，不要连续复位。它不会恢复出厂设置，也不能修复损坏的镜像。

```sh
ipmitool -I lanplus -H BMC_IP -U USERNAME -a mc info
ipmitool -I lanplus -H BMC_IP -U USERNAME -a mc reset cold
```

**本地 DOS / KCS 恢复原厂。** KCS 是主机与板载管理芯片之间的本地通道，网页和网络都不可用时仍有可能工作。以下步骤依据本型号原厂包，未做破坏性恢复实测。

1. 另备可启动的 DOS / FreeDOS U 盘，将原厂包 `AST2400` 目录内的全部文件复制到盘中同名目录，保持名字不变。确认其中是原厂 `X99WS161.ima`。不要用修改版替换它。
2. 在这块主板本机接显示器和键盘，进入启动菜单选择该 U 盘的传统启动项。如需启用 CSM，先记下原设置。引导进入真正的 DOS，切到 U 盘对应盘符及 `AST2400` 目录，执行 `FLASH1.BAT`。不要在 Windows 命令提示符或另一台电脑上运行。
3. 此包的 FLASH1 会先检查 BIOS，再调用 Yaflash 经 KCS 写入并尝试保留配置。检查不通过、提示设备不可达或报错时不要强制写入。不要用 FLASH2 代替，它含强制刷写引导区的参数。看完整工具输出，等待脚本延时和 BMC 初始化结束，再核对设备、网络和登录。恢复临时修改过的启动设置。

若主机无法启动、KCS 也不通、引导区损坏或工具拒绝镜像，软件恢复没有保证。停止反复尝试，联系维修或使用合适的外部编程器。请勿清空事件日志、清除主机 CMOS 或反复拔电来代替 BMC 固件恢复。

[实测与构建记录](BUILD.md) · [原厂 ASMB8 手册](https://dlcdnet.asus.com/pub/ASUS/server/accessory/ASMB8/E10970_ASMB8-iKVM_UM_V2_WEB.pdf) · [华硕 DOS 更新说明](https://rog.asus.com/support/faq/1047906/) · [第三方声明](Notices/)
