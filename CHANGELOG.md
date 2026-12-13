# 更新日志

本项目所有值得记录的改动都会写在这里。

## [v0.8.4] - 2026-11-23

### 依赖
* Wobkot 更新到 [`452046e`](https://github.com/ufm42/wobkot/tree/452046e)
  - 为固件 3.00、3.10、3.20、4.00、4.02、4.03、4.50、4.51 补上了 Relapse 支持。

支持范围因此扩到 **3.00–13.60**。

## [v0.8.3] - 2026-11-21

### 依赖
* Wobkot 更新到 [`8abe4a9`](https://github.com/ufm42/wobkot/tree/8abe4a9)
  - 更新了固件 5.00、5.02、5.10、5.50、6.00、6.02、6.50 的偏移。

## [v0.8.2] - 2026-11-20

* 修掉了 5.xx 固件在漏洞利用之前就被 Wobkot 适配层拒掉的问题。

### 依赖
* [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader)
  更新到提交 [`073718c`](https://github.com/itsPLK/ps5-webkit-remote-loader/tree/073718c)（v0.3.1）。

## [v0.8.1] - 2026-11-20

### 依赖
* Wobkot 更新到 [`38ad28e`](https://github.com/ufm42/wobkot/tree/38ad28e)
  - 为固件 5.00、5.02、5.10、5.50 补上 Relapse 支持。
  - 更新了固件 6.00、6.02、13.40、13.60 的偏移。

支持范围因此扩到 **5.00–13.60**。

## [v0.8.0] - 2026-11-20

* **迁移到 Wobkot**：改用 [ufm42 的 Wobkot](https://github.com/ufm42/wobkot) 作为基础和
  Relapse 实现，把它当作首选的漏洞利用；合适的场景下自动退回 Poops。
  支持范围因此扩到 **6.00–13.60**。

### 依赖
* [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader)
  更新到提交 `2c87626`。

## [v0.7.1] - 2026-11-08

* **修复 Poops 稳定性**：v0.7.0 里为 Relapse 做的一项稳定性修改意外影响到了 Poops，
  导致跑得更慢、内核 panic 更多。
* **清理 Poops 日志**：Poops 的输出干净多了，噪音更少。

### 依赖
* [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader) 更新到 v0.2.2

## [v0.7.0] - 2026-11-06

这个版本大部分改动在 [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader)，
也就是本项目所基于的共享底座。主要变化：

* **Relapse 换到 [notmaj0r](https://github.com/notmaj0r) 的 [Lua 实现](https://github.com/notmaj0r/remote_lua_loader)**：改造成跑在 remote loader 新的 Lua 运行时（LuaK1t）上
* **修复加载过程中的卡死/挂起**：在共享的漏洞利用 runner 里解决了几处导致加载中途卡住或冻结的原因。
* **模块化 AppCache 加载**：把原来单体式的单文件 HTML 包（payload 以 base64 内联）换成铺进 AppCache
  的模块化结构，构建产物体积大幅缩小（`host.py` 约 11.9MB → 约 3.7MB，安装器 `.elf` 约 3.9MB → 约 2.1MB）。
* **自动选择漏洞利用**：按固件版本和网络状态自动挑最合适的：
  - **固件 > 12.00 且 <= 13.60**：Relapse（Poops 不支持 > 12.00）
  - **固件 == 9.05**：Poops（Relapse 不支持 9.05）
  - **网络连接可用**：Relapse
  - **离线（固件 <= 12.00）**：Poops（不需要网络连接也能用）

### 依赖
* [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader) 更新到 v0.2.0
* [ps5-unified-autoloader](https://github.com/itsPLK/ps5-unified-autoloader) 更新到 v0.1.7

## [v0.6.2] - 2026-10-28

- [ps5-unified-autoloader](https://github.com/itsPLK/ps5-unified-autoloader) 更新到 v0.1.6
  - 内含 [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) v0.6.3
- [ps5-elfldr](https://github.com/itsPLK/ps5-elfldr) 更新到 v0.27
- [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader) 更新到 v0.1.2
  - 补上固件 11.40 的 Relapse 支持（致谢：[@tidewell](https://github.com/tidewell)、[@notmaj0r](https://github.com/notmaj0r)）
## [v0.6.1] - 2026-10-08

* **9.05、11.40 和 11.60**：补上缺失的偏移，修好 Poops 支持。
  *（注意：9.05 和 11.40 上的 Relapse 仍然不支持）*

## [v0.6.0] - 2026-10-07

### 统一架构与上游 remote loader 底座
* **单一共享底座**：WebKit Autoloader 现在建在 [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader) 之上，
  把 userland 漏洞利用 runner、ROP 原语和 payload 管线在 Poops 与 Relapse 之间统一起来。
* **开发者迭代与贡献**：想试验、测试或改进 Poops / Relapse 的开发者，现在可以在
  [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader) 里通过网络（9027 端口）加载 payload 轻松动手。
  在那个仓库里做出的改进可以往上提，两个项目都能直接受益。

### 移除 umtx2（固件 <= 5.50）
* **移除旧的 umtx2 支持**：这个版本不再支持用 umtx2 跑 1.00–5.50 固件。那条路早就不更新了，
  而且挡着开发与架构调整。
* **未来可能补回低版本支持**：如果 [ps5-webkit-remote-loader](https://github.com/itsPLK/ps5-webkit-remote-loader)
  支持了更低版本的固件，这里也可能跟着补回来。欢迎把低版本支持贡献到新的统一底座上！

### 漏洞利用与稳定性改进
* **Relapse 稳定性**：Relapse 链的稳定性与可靠性改进。

---

更早版本的更新日志见 [GitHub Releases](https://github.com/q1378659137/ps5-webkit-autoloader/releases)。
