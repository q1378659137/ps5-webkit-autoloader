/*
 * HTTP 服务 —— 从生成的文件注册表里取前端文件发出去，
 * 并处理 /install 路由（缓存完整后安装主屏幕应用并关掉服务）。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <microhttpd.h>

#include "wkali.h"
#include "http_server.h"
#include "file_registry.h"
#include "inflate.h"
#include "app_installer.h"
#include "webkit_cleaner.h"
#include "simulate_corrupt.h"

/* CORS 故意给 `*`：安装器页面也会由 PC 上的 host（manuals.playstation.net，HTTPS）
 * 提供，那边会跨源 XHR 这台主机上的服务（http://127.0.0.1:18181），
 * 用来取 /version 和 /install。这个服务只绑 127.0.0.1，活几秒就退，
 * 只要这个流程不变就别收紧。 */
#define CORS_ORIGIN "*"

/* 共享标志 —— /install 或 /exit 成功时置 0，由主循环读取。
 * 用原子量，保证连接线程里的写入对主循环可见。 */
atomic_int http_keep_running = 1;

/* 只有 /install 成功时才置 1，退出时据此判断要不要报成功。 */
atomic_int install_completed = 0;

/* /clear-webkit-data 成功时置 1，主循环读它来决定要不要重新打开浏览器。
 * 用原子量，保证连接线程里的写入对主循环可见。 */
atomic_int webkit_data_cleared = 0;

/* Wobkot 支持 PS5 3.00–13.60。固件版本从 User-Agent 里读，
 * 桌面端测试时用 ?fw= 参数。 */
static int firmware_supported(struct MHD_Connection *conn) {
    const char *ua = MHD_lookup_connection_value(conn, MHD_HEADER_KIND, "User-Agent");
    const char *ps5 = ua ? strstr(ua, "PlayStation 5/") : NULL;
    const char *fw_arg = MHD_lookup_connection_value(conn, MHD_GET_ARGUMENT_KIND, "fw");
    float fw = ps5 ? strtof(ps5 + 14, NULL) : (fw_arg ? strtof(fw_arg, NULL) : 0);
    if (fw == 0) return 1; /* desktop preview */
    return fw >= 3.00f && fw <= 13.60f;
}

static void add_cors_headers(struct MHD_Response *resp) {
    MHD_add_response_header(resp, "Access-Control-Allow-Origin", CORS_ORIGIN);
}

static const FileEntry *registry_lookup(const char *url) {
    if (strcmp(url, ROUTE_INDEX) == 0)
        return file_registry_find(ROUTE_INDEX_HTML);
    return file_registry_find(url);
}

enum MHD_Result http_on_request(void *cls, struct MHD_Connection *conn,
                                const char *url, const char *method,
                                const char *version, const char *upload_data,
                                size_t *upload_data_size, void **con_cls) {

    (void)cls;
    (void)version;
    (void)upload_data;
    (void)upload_data_size;
    /* 处理 CORS 预检（OPTIONS） */
    if (strcmp(method, "OPTIONS") == 0) {
        struct MHD_Response *resp =
            MHD_create_response_from_buffer(0, NULL, MHD_RESPMEM_PERSISTENT);
        add_cors_headers(resp);
        MHD_add_response_header(resp, "Access-Control-Allow-Methods",
                                "GET, OPTIONS");
        MHD_add_response_header(resp, "Access-Control-Allow-Headers",
                                "Content-Type");
        enum MHD_Result ret = MHD_queue_response(conn, MHD_HTTP_OK, resp);
        MHD_destroy_response(resp);
        return ret;
    }

    /* ── 新请求的首次调用 ──────────────────────────────────── */
    if (*con_cls == NULL) {
        *con_cls = (void *)1;
        return MHD_YES;
    }

    struct MHD_Response *resp = NULL;
    int http_status = MHD_HTTP_OK;
    /* 这个请求能不能开始缓存：只看请求本身（User-Agent），
     * 请求之间不记状态。不支持的固件上，入口页会去掉 manifest 属性再发，
     * AppCache 就根本起不来。支持的固件则直接缓存 autoloader 页面，
     * 不需要用户手动选。
     */
    int cache_allowed = firmware_supported(conn);
    int entry_page = strcmp(url, ROUTE_INDEX) == 0 || strcmp(url, ROUTE_INDEX_HTML) == 0;

    if (strcmp(url, ROUTE_INSTALL) == 0) {
        /* AppCache 缓存满之后由安装器页面调这里。主屏幕应用只在这时安装/更新，
         * 启动阶段绝不做，所以不会给半个缓存建快捷方式。失败的话服务继续开着，
         * 页面上会提示用户重新运行安装器。 */
        int err = installer_install_app_if_needed();
        if (err == 0) {
            installer_log("[WKALI] 应用已安装，正在停止服务…\n");
            resp = MHD_create_response_from_buffer(strlen("OK"), (void *)"OK",
                                                   MHD_RESPMEM_PERSISTENT);
            MHD_add_response_header(resp, "Content-Type", "text/plain");
            http_status = MHD_HTTP_OK;
            atomic_store(&install_completed, 1);
            atomic_store(&http_keep_running, 0);
        } else {
            installer_log("[WKALI] 应用安装失败（%d），服务继续运行。\n", err);
            const char *fail = "Install failed";
            resp = MHD_create_response_from_buffer(strlen(fail), (void *)fail,
                                                   MHD_RESPMEM_PERSISTENT);
            MHD_add_response_header(resp, "Content-Type", "text/plain");
            http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
        }
    } else if (strcmp(url, ROUTE_EXIT) == 0) {
        installer_log("[WKALI] 客户端请求退出，正在停止服务…\n");
        resp = MHD_create_response_from_buffer(2, (void *)"OK",
                                               MHD_RESPMEM_PERSISTENT);
        MHD_add_response_header(resp, "Content-Type", "text/plain");
        http_status = MHD_HTTP_OK;
        atomic_store(&http_keep_running, 0);
    } else if (strcmp(url, ROUTE_VERSION) == 0) {
        resp = MHD_create_response_from_buffer(strlen(WKAL_FULL_VERSION),
                                               (void *)WKAL_FULL_VERSION,
                                               MHD_RESPMEM_PERSISTENT);
        MHD_add_response_header(resp, "Content-Type", "text/plain");
        extern int sceUserServiceGetForegroundUser(int *);
        int uid = -1;
        if (sceUserServiceGetForegroundUser(&uid) == 0 && uid > 0) {
            char uid_hdr[32];
            snprintf(uid_hdr, sizeof(uid_hdr), "%08x", (unsigned int)uid);
            MHD_add_response_header(resp, "X-User-Id", uid_hdr);
        }
    } else if (strcmp(url, "/logs") == 0) {
        const char *pos_str = MHD_lookup_connection_value(conn, MHD_GET_ARGUMENT_KIND, "pos");
        size_t pos = 0;
        if (pos_str) pos = (size_t)strtoull(pos_str, NULL, 10);

        char *logs = malloc(16384 + 64);
        if (logs) {
            size_t copied = installer_wait_logs(&pos, logs, 16384);
            /* 把新的偏移量作为 HTTP 头带上，客户端才知道进度 */
            resp = MHD_create_response_from_buffer(copied, (void *)logs, MHD_RESPMEM_MUST_FREE);
            char pos_hdr[64];
            snprintf(pos_hdr, sizeof(pos_hdr), "%zu", pos);
            MHD_add_response_header(resp, "X-Log-Pos", pos_hdr);
            MHD_add_response_header(resp, "Content-Type", "text/plain");
        } else {
            const char *oom = "500 Internal Server Error\n";
            resp = MHD_create_response_from_buffer(strlen(oom), (void *)oom, MHD_RESPMEM_PERSISTENT);
        }
    } else if (strcmp(url, ROUTE_CLEAR_WEBKIT_DATA) == 0) {
        int err = installer_clear_webkit_data();
        if (err == 0) {
            installer_log("[WKALI] WebKit 数据已清除，即将重启浏览器。\n");
            simulate_on_clear_success();
            resp = MHD_create_response_from_buffer(2, (void *)"OK",
                                                   MHD_RESPMEM_PERSISTENT);
            MHD_add_response_header(resp, "Content-Type", "text/plain");
            http_status = MHD_HTTP_OK;
            atomic_store(&webkit_data_cleared, 1);
        } else {
            installer_log("[WKALI] WebKit 数据清除失败。\n");
            const char *fail = "Clear failed";
            resp = MHD_create_response_from_buffer(strlen(fail), (void *)fail,
                                                   MHD_RESPMEM_PERSISTENT);
            MHD_add_response_header(resp, "Content-Type", "text/plain");
            http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
        }
    } else {
        const FileEntry *entry = registry_lookup(url);
        if (entry) {
            /* 重复的根路径请求和日志轮询不写进屏幕上的日志；
             * /index.html 保留，用来显示它那次明确的缓存下载。 */
            if (strcmp(url, ROUTE_INDEX) != 0 && strcmp(url, "/logs") != 0) {
                installer_log("[HTTP] 正在提供 %s（大小：%u）\n", url, entry->size);
            }
            void *payload = (void *)entry->data;
            size_t payload_size = entry->size;
            enum MHD_ResponseMemoryMode mem_mode = MHD_RESPMEM_PERSISTENT;
            unsigned char *decompressed = NULL;

            if (entry->compressed) {
                /* 把这段 raw DEFLATE 数据解开（installer/common/inflate.c，内置的 puff）
                 * 放到新的堆缓冲里；交给 MHD 用 MUST_FREE 释放。 */
                decompressed = malloc(entry->orig_size + 1);
                if (!decompressed) {
                    const char *oom = "503 Out of Memory\n";
                    resp = MHD_create_response_from_buffer(strlen(oom),
                                                           (void *)oom,
                                                           MHD_RESPMEM_PERSISTENT);
                    MHD_add_response_header(resp, "Content-Type", "text/plain");
                    http_status = MHD_HTTP_SERVICE_UNAVAILABLE;
                    add_cors_headers(resp);
                    enum MHD_Result ret = MHD_queue_response(conn, http_status, resp);
                    MHD_destroy_response(resp);
                    return ret;
                }
                unsigned long destlen = entry->orig_size;
                unsigned long sourcelen = entry->size;
                int err = puff(decompressed, &destlen, entry->data, &sourcelen);
                if (err != 0) {
                    free(decompressed);
                    const char *bad = "500 Inflate Error\n";
                    resp = MHD_create_response_from_buffer(strlen(bad),
                                                           (void *)bad,
                                                           MHD_RESPMEM_PERSISTENT);
                    MHD_add_response_header(resp, "Content-Type", "text/plain");
                    http_status = MHD_HTTP_INTERNAL_SERVER_ERROR;
                    add_cors_headers(resp);
                    enum MHD_Result ret = MHD_queue_response(conn, http_status, resp);
                    MHD_destroy_response(resp);
                    return ret;
                }
                decompressed[destlen] = '\0';
                payload = decompressed;
                payload_size = destlen;
                mem_mode = MHD_RESPMEM_MUST_FREE;
            }


            /* 测试用的模拟钩子（不编 SIMULATE=1|2 时什么都不做） */
            simulate_corrupt_manifest(url, &payload, &payload_size, &mem_mode);

            /* 去掉 manifest 属性，AppCache 在不支持的固件上就不会启动。 */
            if (entry_page && !cache_allowed) {
                char *copy = malloc(payload_size + 64);
                if (!copy) {
                    if (mem_mode == MHD_RESPMEM_MUST_FREE) free(payload);
                    return MHD_NO;
                }
                memcpy(copy, payload, payload_size);
                copy[payload_size] = '\0';
                if (mem_mode == MHD_RESPMEM_MUST_FREE) free(payload);
                payload = copy;
                mem_mode = MHD_RESPMEM_MUST_FREE;
                char *attribute = strstr(copy, " manifest=\"/cache.appcache\"");
                if (attribute) memset(attribute, ' ', strlen(" manifest=\"/cache.appcache\""));
            }

            resp = MHD_create_response_from_buffer(payload_size, payload,
                                                   mem_mode);
            MHD_add_response_header(resp, "Content-Type", entry->content_type);
            if (strcmp(url, ROUTE_CACHE_MANIFEST) == 0 ||
                strstr(entry->content_type, "text/html") != NULL) {
                MHD_add_response_header(resp, "Cache-Control",
                                        "no-cache, must-revalidate");
            }
        } else {
            const char *not_found = "404 Not Found\n";
            resp = MHD_create_response_from_buffer(strlen(not_found),
                                                   (void *)not_found,
                                                   MHD_RESPMEM_PERSISTENT);
            MHD_add_response_header(resp, "Content-Type", "text/plain");
            http_status = MHD_HTTP_NOT_FOUND;
        }
    }

    if (!resp)
        return MHD_NO;

    add_cors_headers(resp);
    enum MHD_Result ret = MHD_queue_response(conn, http_status, resp);
    MHD_destroy_response(resp);

    return ret;
}
