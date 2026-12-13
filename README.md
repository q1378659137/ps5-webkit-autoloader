<p align="center">
 <img src="./assets/icon.svg" width="128" />
</p>
<h1 align="center">PS5 WebKit Autoloader</h1>
&nbsp;
<p align="center">自动加载 WebKit 漏洞利用和你的 elf payload。<br>支持固件 <b>3.00&ndash;13.60</b>。</p>

<p align="center">
    <b>其它 Autoloader：</b><br>
    <a href="https://github.com/itsPLK/ps5-y2jb-autoloader">Y2JB</a> |
    <a href="https://github.com/itsPLK/ps5-bdjb-autoloader">BD-JB</a> |
    <a href="https://github.com/itsPLK/ps5-lua-autoloader">Lua</a>
</p>

## 为什么用 WebKit Autoloader？

平时加载 WebKit 漏洞利用，是把 PS5 的 DNS 指到互联网上某个人架设的服务器上。这等于把信任交给那个服务器的维护者 —— 一旦它挂了、改了内容或者消失了，你的方式就废了。

这个 autoloader 换了个做法：

- **完全离线，不依赖第三方 DNS。** 从 PC 上装一次之后，所有东西都由你的 PS5 自己提供。外面没有任何东西会挂掉，也不会背着你被改。
- **装一次，之后走主屏幕快捷方式。** 装好以后不需要 PC、也不需要网络 —— 从主屏幕启动「WebKit Autoloader」就行。
- **payload 还是你熟悉的那套发法。** 漏洞链跑完之后，payload 的发送方式和 [Y2JB](https://github.com/itsPLK/ps5-y2jb-autoloader) / [BD-JB](https://github.com/itsPLK/ps5-bdjb-autoloader) / [Lua](https://github.com/itsPLK/ps5-lua-autoloader) 这些 autoloader 一样 —— 走 **Payload Manager**，或者自己写 `autoload.txt`。


## 安装步骤

有两种装法，取决于你的主机是不是已经越狱。

### 已经越狱？直接加载安装器 ELF

1. 从 [Releases](https://github.com/q1378659137/ps5-webkit-autoloader/releases) 页面下载 `webkit-autoloader-installer_vX.Y.Z.elf`。
2. 用 `elfldr` 发到 PS5，或者从 Payload Manager 里启动它。
3. 安装器会打开浏览器去缓存 autoloader 页面，在主屏幕创建 **WebKit Autoloader** 应用，然后退出。
4. **重启一次**，然后从主屏幕启动 **WebKit Autoloader**。

### 还没越狱

如果还没越狱，初次安装需要先在 PC 上本地架设漏洞利用：

1. 从 [Releases](https://github.com/q1378659137/ps5-webkit-autoloader/releases) 下载 `webkit-autoloader-host.py`（或 `.exe`），在同网络的 PC 上运行。
2. 在 PS5 上，把网络的 DNS 服务器设成那台 PC 的 IP。
3. 从 设定 里打开**用户指南**，它会跑安装器，把 **WebKit Autoloader** 应用加到主屏幕。
4. **重启一次**，然后从主屏幕启动 **WebKit Autoloader**。

## 怎么用

配置 payload 有两种方式：

### 🟢 方式 1：Payload Manager

如果没有找到 `autoload.txt` 配置，autoloader 会自动启动 **[Payload Manager](https://github.com/itsPLK/ps5-payload-manager)** —— 一个带网页界面的完整 PS5 payload 管理器。你可以直接在浏览器里配置并发送 payload，不用手动写配置文件，也不用提前把 ELF 拷过去。

直接跑 autoloader 就行 —— 什么都没配的话，Payload Manager 会自己起来。

> **注意：** Payload Manager 自己也有内置的 autoload 功能，可以配置启动时自动加载哪些 payload，全部通过它的网页界面管理。这套和下面说的 `autoload.txt` 机制是两回事。

---

### ⚙️ 方式 2：手动配置（`autoload.txt`）

想要一条固定、自动的 payload 链，可以手动配置：

- 建一个名为 `ps5_autoloader` 的目录。
- 在这个目录里放你的 `.elf` / `.bin` 文件和 `autoload.txt`。
  - 在 `autoload.txt` 里一行一个文件名，列出要加载的文件。
  - 文件名区分大小写 —— 每个名字必须和文件完全一致。
  - 可以加 `!1000` 这样的行，让加载器等 1000 毫秒再发下一个 payload。
- 把 `ps5_autoloader` 目录放到下面任一位置（按优先级，越靠前越优先）：
  - U 盘根目录
  - 内置硬盘：`/data/ps5_autoloader`

> **注意：** 一旦找到 `autoload.txt` 配置，**不会**自动启动 Payload Manager。如果你还想用 Payload Manager，把 `pldmgr.elf` 放进 `ps5_autoloader` 目录并写进 `autoload.txt`。

## 其它说明

<Details>
<Summary><i>怎么更新 autoloader？</i></Summary>

autoloader 的内容缓存在主机上，所以更新和第一次安装完全一样：拿新发行版的文件，照 **[安装步骤](#安装步骤)** 再做一遍。

最新版的安装器 payload 会重建主屏幕应用，并帮你刷新缓存页面。U 盘 / 内置存储上的 payload 和 `autoload.txt` 一律不动。
</Details>

<Details>
<Summary><i>怎么用自定义的 ELF Loader？</i></Summary>

autoloader 用的是改过的 **elfldr**，只接受来自 PS5 本机（localhost）的连接。这样更安全：网络里别的设备没法往你的主机发 payload。

如果你想用一个"普通"的 ELF Loader（允许任意设备发 payload），从 **Payload Manager** 里加载它就行。

另一种情况，如果你用的是手动配置文件（`autoload.txt`）：
1. 把自定义 ELF Loader（比如 `elfldr.elf`）放进 `ps5_autoloader` 目录。
2. 把 `elfldr.elf` 写进 `autoload.txt`。
3. **注意**：如果在 `autoload.txt` 里紧跟着 `elfldr.elf` 还要发别的 payload，就在它后面加一条等待命令（比如 `!4000` 表示等 4 秒），给新的 ELF Loader 时间起来监听，再发后面的 payload。

`autoload.txt` 示例：
```text
# 加载自定义 ELF Loader
elfldr.elf
# 给它 4 秒启动（只有还要继续发 payload 时才需要）
!4000
# 发送其它 payload
etaHEN.elf
```
</Details>

---

## 给开发者

想自己写或测 WebKit payload，可以看 [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader)（本项目就是基于它做的）。它让你通过 9027 端口直接在网络上发送并运行 JavaScript payload。

用 `./build_release.sh` 构建两个发行产物（需要 Docker）。模块化页面用的是 remote-loader 里内置的 Wobkot userland，带 Relapse 和 Poops。
`autoloader.js` 仍然是第一个 payload，负责挑漏洞利用；`autoload.js` 最后执行，此时选中的漏洞利用已经把 elfldr 拉起来了。离线检查用 `make test`，本地预览用 `make dev`。细节见 [ARCHITECTURE.md](ARCHITECTURE.md)。

## 致谢

* **[ufm42](https://github.com/ufm42)** —— [Wobkot](https://github.com/ufm42/wobkot)，现在的 userland、ROP 和 Relapse 基础
* **[jordyidk](https://github.com/jordyidk)** 及贡献者 —— [slopkit (Poops)](https://github.com/jordyidk/slopkit)
* **[soniciso1](https://github.com/soniciso1)**、**[ntfargo](https://github.com/ntfargo)** 及贡献者 —— [Relapse](https://github.com/soniciso1/relapse)
* **[john-tornblom](https://github.com/john-tornblom)** —— [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk/) 和 [elfldr](https://github.com/ps5-payload-dev/elfldr)
* 运行时和工具链的致谢见 [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader)。
* 以及 PS5 自制圈里所有出过力的人。

英文版说明见 [README.en.md](README.en.md)。

## 免责声明

本工具按"现状"提供，仅供研究与开发使用。使用风险自负。开发者不对使用本软件造成的任何损坏、数据丢失或后果负责。

## 许可证

本项目采用 GPL-3.0 许可证。

## 捐助
- [捐助 PLK](DONATE.md)

## Star 历史

<a href="https://www.star-history.com/?repos=itsplk%2Fps5-webkit-autoloader&type=date&releases=&legend=bottom-right">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/chart?repos=itsplk/ps5-webkit-autoloader&type=date&theme=dark&legend=bottom-right" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/chart?repos=itsplk/ps5-webkit-autoloader&type=date&legend=bottom-right" />
   <img alt="Star 历史图" src="https://api.star-history.com/chart?repos=itsplk/ps5-webkit-autoloader&type=date&legend=bottom-right" />
 </picture>
</a>
