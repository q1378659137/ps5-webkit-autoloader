#pragma once

/* WebKit Autoloader（WKAL）内容的基础版本号。
 * autoloader 前端一改就升它 —— 它会触发 app-cache 更新，
 * 同时也标出配套的 WKALI 安装器构建。 */
#define WKAL_VERSION "0.9.0"

/* 完整构建版本（稳定版：<base>；开发版：<base>-dev-<hash|时间戳>），
 * 由 tools/gen_version.py 生成 —— 见 include/wkali_version.h */
#include "wkali_version.h"

/* 网络设置 —— 端口随便挑了一个，避免和其他自制程序 HTTP 服务撞车
 * （必须和 assets/param.json.template 里的 deeplink 一致） */
#define WKALI_PORT 18181

/* 装好的主屏幕应用的 Title ID（应用名 "WebKit Autoloader"） */
#define WKAL_TITLE_ID "WKAL00001"

/* 进程标识 —— 启动时用来干掉残留的安装器进程 */
#define WKALI_THREAD_NAME "wkali.elf"

/* 路由 */
#define ROUTE_INDEX "/"
#define ROUTE_INDEX_HTML "/index.html"
#define ROUTE_CACHE_MANIFEST "/cache.appcache"
#define ROUTE_INSTALL "/install"
#define ROUTE_VERSION "/version"
#define ROUTE_CLEAR_WEBKIT_DATA "/clear-webkit-data"
#define ROUTE_EXIT "/exit"

/* 原生平台辅助函数由 remote-loader 提供。 */
#include "installer_support.h"
