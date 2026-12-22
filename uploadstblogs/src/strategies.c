/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2025 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file strategies.c
 * @brief Upload strategy implementations
 * 
 * Combines strategy_dcm, strategy_ondemand, and strategy_reboot functionality.
 * Each strategy has its own setup, archive, upload, and cleanup phases.
 * 
 * Strategy Summary:
 * - DCM: Batched uploads from DCM_LOG_PATH, entire directory deleted after upload
 * - ONDEMAND: Immediate upload from temp directory, original logs preserved
 * - REBOOT: Previous boot logs with timestamp manipulation and permanent backup
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/inotify.h>
#include <curl/curl.h>
#include "strategy_handler.h"
#include "archive_manager.h"
#include "upload_engine.h"
#include "file_operations.h"
#include "common_device_api.h"
#include "system_utils.h"
#include "rbus_interface.h"
#include "rdk_debug.h"
#include "event_manager.h"
#include "cleanup_handler.h"
#include "downloadUtil.h"
#include "json_parse.h"
#include "urlHelper.h"
#include "secure_wrapper.h"

#define ONDEMAND_TEMP_DIR "/tmp/log_on_demand"
#define DEFAULT_DL_ALLOC        1024

/* ==========================
   DCM Strategy Implementation
   ========================== */

/* Forward declarations */
static int dcm_setup(RuntimeContext* ctx, SessionState* session);
static int dcm_archive(RuntimeContext* ctx, SessionState* session);
static int dcm_upload(RuntimeContext* ctx, SessionState* session);
static int dcm_cleanup(RuntimeContext* ctx, SessionState* session, bool upload_success);

static int getJsonRpc(char *post_data, DownloadData *pJsonRpc)
{
    void *Curl_req = NULL;
    int httpCode = 0;
    FileDwnl_t req_data;
    int curl_ret_code = -1;
    char header[] = "Content-Type: application/json";

    if (pJsonRpc->pvOut != NULL) {
        memset(&req_data, 0, sizeof(req_data));
        req_data.pHeaderData = header;
        req_data.pDlHeaderData = NULL;
        req_data.pPostFields = post_data;
        req_data.pDlData = pJsonRpc;
        snprintf(req_data.url, sizeof(req_data.url), "%s", THUNDER_JSONRPC_URL);

        Curl_req = doCurlInit();
        if (Curl_req != NULL) {
            curl_ret_code = getJsonRpcData(Curl_req, &req_data, NULL, &httpCode);
            doStopDownload(Curl_req);
        } else {
            RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, "[%s:%d] doCurlInit failed\n", __FUNCTION__, __LINE__);
        }
    } else {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, "[%s:%d] Failed to allocate memory\n", __FUNCTION__, __LINE__);
    }
    return curl_ret_code;
}

bool check_internet_connectivity(void)
{
    bool isconnected = false;
    DownloadData DwnLoc;
    JSON *pJson = NULL;
    JSON *pItem = NULL;
    JSON *res_val = NULL;
    char status[20] = {0};

    char post_data4[] = "{\"jsonrpc\":\"2.0\",\"id\":\"42\",\"method\": \"org.rdk.NetworkManager.IsConnectedToInternet\", \"params\" : { \"ipversion\" : \"IPv4\"}}";
    char post_data6[] = "{\"jsonrpc\":\"2.0\",\"id\":\"42\",\"method\": \"org.rdk.NetworkManager.IsConnectedToInternet\", \"params\" : { \"ipversion\" : \"IPv6\"}}";

    if (allocDowndLoadDataMem(&DwnLoc, DEFAULT_DL_ALLOC) == 0) {
        if (0 != getJsonRpc(post_data4, &DwnLoc)) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] isconnected JsonRpc call failed\n", __FUNCTION__, __LINE__);
            if (DwnLoc.pvOut != NULL) { free(DwnLoc.pvOut); }
            return isconnected;
        }

        pJson = ParseJsonStr((char *)DwnLoc.pvOut);
        if (pJson != NULL) {
            pItem = GetJsonItem(pJson, "result");
            if (pItem != NULL) {
                res_val = GetJsonItem(pItem, "status");
                if (res_val != NULL && res_val->valuestring != NULL) {
                    strncpy(status, res_val->valuestring, sizeof(status) - 1);
                    status[sizeof(status) - 1] = '\0';
                    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] status = %s\n", __FUNCTION__, __LINE__, status);

                    if (strcmp(status, "NO_INTERNET") != 0) {
                        isconnected = true;
                    } else {
                        /* IPv4 has no internet, try IPv6 */
                        if (0 != getJsonRpc(post_data6, &DwnLoc)) {
                            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] isconnected IPv6 JsonRpc call failed\n", __FUNCTION__, __LINE__);
                            FreeJson(pJson);
                            if (DwnLoc.pvOut != NULL) { free(DwnLoc.pvOut); }
                            return isconnected;
                        }
                        FreeJson(pJson);
                        pJson = ParseJsonStr((char *)DwnLoc.pvOut);
                        if (pJson != NULL) {
                            pItem = GetJsonItem(pJson, "result");
                            if (pItem != NULL) {
                                res_val = GetJsonItem(pItem, "status");
                                if (res_val != NULL && res_val->valuestring != NULL) {
                                    strncpy(status, res_val->valuestring, sizeof(status) - 1);
                                    status[sizeof(status) - 1] = '\0';
                                    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] IPv6 status = %s\n", __FUNCTION__, __LINE__, status);
                                    if (strcmp(status, "NO_INTERNET") != 0) {
                                        isconnected = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            FreeJson(pJson);
        }

        if (DwnLoc.pvOut != NULL) {
            free(DwnLoc.pvOut);
        }
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] isconnected status = %d\n", __FUNCTION__, __LINE__, isconnected);
    return isconnected;
}

time_t apply_ntp_fallback_time(void)
{
    char time_buf[32] = {0};
    long epoch;
    FILE *fp;

    fp = fopen(SYSTIMEMGR_CLOCK_FILE, "r");
    if (!fp) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] systimemgr clock file %s not readable (errno=%d)\n", __FUNCTION__, __LINE__, SYSTIMEMGR_CLOCK_FILE, errno);
        return 0;
    }
    if (fgets(time_buf, (int)sizeof(time_buf), fp) == NULL) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] systimemgr clock file %s is empty\n", __FUNCTION__, __LINE__, SYSTIMEMGR_CLOCK_FILE);
        fclose(fp);
        return 0;
    }
    fclose(fp);

    epoch = strtol(time_buf, NULL, 10);
    if (epoch <= 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] systimemgr returned invalid epoch string: '%s'\n", __FUNCTION__, __LINE__, time_buf);
        return 0;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Using last-known-good time epoch=%ld from systimemgr for archive name\n", __FUNCTION__, __LINE__, epoch);
    return (time_t)epoch;
}

void trigger_reboot_info_update(void)
{
    struct stat st;

    if (stat(PATH_FLAG_INVOCATION, &st) != 0) {
        int rc = v_secure_system("/usr/bin/update-prev-reboot-info >> /opt/logs/rebootreason.log 2>&1");
        if (rc == 0) {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Trigger reboot reason update: update_previous_reboot_info.sh\n", __FUNCTION__, __LINE__);
        } else {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Failed to trigger update_previous_reboot_info.sh (rc=%d)\n", __FUNCTION__, __LINE__, rc);
        }
    }
}

int wait_for_sentinel(const char *flag_path, const char *watch_dir, const char *filename, unsigned int timeout_s)
{
    /* Fast path: sentinel already present */
    if (access(flag_path, F_OK) == 0) {
        return 0;
    }

    int ifd = inotify_init1(IN_CLOEXEC);
    if (ifd < 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] inotify_init1 failed (errno=%d) \n", __FUNCTION__, __LINE__, errno);
        return -1;
    }
    if (ifd >= FD_SETSIZE) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] inotify fd %d exceeds FD_SETSIZE\n", __FUNCTION__, __LINE__, ifd);
        close(ifd);
        return -1;
    }

    int wd = inotify_add_watch(ifd, watch_dir, IN_CREATE | IN_MOVED_TO);
    if (wd < 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] inotify_add_watch on %s failed (errno=%d) \n", __FUNCTION__, __LINE__, watch_dir, errno);
        close(ifd);
		return -1;
    }

    /* Re-check after watch is set — closes race between access() and add_watch */
    if (access(flag_path, F_OK) == 0) {
        inotify_rm_watch(ifd, wd);
        close(ifd);
        return 0;
    }

    {
        struct timespec deadline;
        if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] clock_gettime failed (errno=%d) \n", __FUNCTION__, __LINE__, errno);
            inotify_rm_watch(ifd, wd);
            close(ifd);
			return -1;
        }
        deadline.tv_sec += (time_t)timeout_s;

        int found = 0;
        char buf[sizeof(struct inotify_event) + NAME_MAX + 1];

        while (!found) {
            struct timespec now;
            if (clock_gettime(CLOCK_MONOTONIC, &now) == 0 &&
                now.tv_sec >= deadline.tv_sec) {
                break; /* timeout */
            }

            struct timeval tv = {2, 0};
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET((unsigned)ifd, &fds);

            int ret = select(ifd + 1, &fds, NULL, NULL, &tv);
            if (ret < 0) {
                if (errno == EINTR) { continue; }
                break;
            }
            if (ret == 0) { continue; } /* heartbeat — re-check deadline */

            ssize_t len = read(ifd, buf, sizeof(buf));
            if (len <= 0) { continue; }

            ssize_t offset = 0;
            while (offset < len) {
                struct inotify_event *ev =
                    (struct inotify_event *)(buf + offset);
                if (ev->len > 0 && strcmp(ev->name, filename) == 0) {
                    found = 1;
                    break;
                }
                offset += (ssize_t)(sizeof(struct inotify_event) + ev->len);
            }
        }

        inotify_rm_watch(ifd, wd);
        close(ifd);
        return found ? 0 : -1;
    }
}

int wait_for_reboot_reason(void)
{
    return wait_for_sentinel(PATH_FLAG_INVOCATION, PATH_FLAG_INVOCATION_DIR, PATH_FLAG_INVOCATION_FILENAME, REBOOT_POLL_TIMEOUT_S);
}

int wait_for_telemetry_prevlogs_done(void)
{
    return wait_for_sentinel(TELEMETRY_PREVLOGS_DONE_FLAG, TELEMETRY_PREVLOGS_DONE_DIR, TELEMETRY_PREVLOGS_DONE_FILENAME, TELEMETRY_PREVLOGS_TIMEOUT_S);
}

/**
 * @brief Read upload_flag from DCMSettings.conf
 * @return true if upload is enabled, false otherwise
 * 
 * Shell script equivalent:
 * if [ -f "/tmp/DCMSettings.conf" ]; then
 *     upload_flag=`cat /tmp/DCMSettings.conf | grep 'urn:settings:LogUploadSettings:upload' | cut -d '=' -f2 | sed 's/^"//' | sed 's/"$//'`
 * fi
 */
static bool read_dcm_upload_flag(void)
{
    const char* dcm_settings_file = "/tmp/DCMSettings.conf";
    FILE* fp = fopen(dcm_settings_file, "r");
    
    if (!fp) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB,
                "[%s:%d] DCMSettings.conf not found, assuming upload enabled\n",
                __FUNCTION__, __LINE__);
        return true;  // Default to enabled if file doesn't exist
    }
    
    bool upload_enabled = false;
    char line[512];
    
    // Search for "urn:settings:LogUploadSettings:upload" line
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "urn:settings:LogUploadSettings:upload")) {
            // Extract value after '='
            char* equals = strchr(line, '=');
            if (equals) {
                equals++; // Move past '='
                
                // Skip whitespace and quotes
                while (*equals && (isspace(*equals) || *equals == '"')) {
                    equals++;
                }
                
                // Check if value is "true"
                if (strncasecmp(equals, "true", 4) == 0) {
                    upload_enabled = true;
                }
                
                RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB,
                        "[%s:%d] DCM upload_flag from DCMSettings.conf: %s\n",
                        __FUNCTION__, __LINE__, upload_enabled ? "true" : "false");
            }
            break;
        }
    }
    
    fclose(fp);
    return upload_enabled;
}

/* Handler definition */
const StrategyHandler dcm_strategy_handler = {
    .setup_phase = dcm_setup,
    .archive_phase = dcm_archive,
    .upload_phase = dcm_upload,
    .cleanup_phase = dcm_cleanup
};

/* Copy regular files (not directories) from LOG_PATH to DCM_LOG_PATH.
 * Equivalent to script copyOptLogsFiles(). */
static int copy_opt_logs_files(const char* src_dir, const char* dest_dir)
{
    DIR* dir = opendir(src_dir);
    if (!dir) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB,
                "[%s:%d] Failed to open source dir: %s\n", __FUNCTION__, __LINE__, src_dir);
        return -1;
    }

    struct dirent* entry;
    int count = 0;
    char src_path[MAX_PATH_LENGTH];
    char dest_path[MAX_PATH_LENGTH];

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        if (entry->d_type == DT_DIR)
            continue;

        snprintf(src_path, sizeof(src_path), "%s/%s", src_dir, entry->d_name);
        snprintf(dest_path, sizeof(dest_path), "%s/%s", dest_dir, entry->d_name);
        if (copy_file(src_path, dest_path))
            count++;
    }
    closedir(dir);
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB,
            "[%s:%d] Copied %d files from %s to %s\n",
            __FUNCTION__, __LINE__, count, src_dir, dest_dir);
    return count;
}

/* Recursively copy directory contents from src to dest. */
static int copy_dir_recursive(const char* src_dir, const char* dest_dir)
{
    DIR* dir = opendir(src_dir);
    if (!dir) return -1;

    struct dirent* entry;
    int count = 0;
    char src_path[MAX_PATH_LENGTH];
    char dest_path[MAX_PATH_LENGTH];

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        snprintf(src_path, sizeof(src_path), "%s/%s", src_dir, entry->d_name);
        snprintf(dest_path, sizeof(dest_path), "%s/%s", dest_dir, entry->d_name);

        if (entry->d_type == DT_DIR) {
            if (!create_directory(dest_path)) {
                continue;
            }
            int ret = copy_dir_recursive(src_path, dest_path);
            if (ret > 0) count += ret;
        } else {
            if (copy_file(src_path, dest_path))
                count++;
        }
    }
    closedir(dir);
    return count;
}

/* Copy all files/directories from LOG_PATH to DCM_LOG_PATH, excluding
 * dcm, PreviousLogs, PreviousLogs_backup.
 * Equivalent to script copyAllFiles(). */
static int copy_all_files_to_dcm(const char* src_dir, const char* dest_dir)
{
    static const char* exclude[] = {"dcm", "PreviousLogs_backup", "PreviousLogs", NULL};

    DIR* dir = opendir(src_dir);
    if (!dir) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB,
                "[%s:%d] Failed to open source dir: %s\n", __FUNCTION__, __LINE__, src_dir);
        return -1;
    }

    struct dirent* entry;
    int count = 0;
    char src_path[MAX_PATH_LENGTH];
    char dest_path[MAX_PATH_LENGTH];

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        bool skip = false;
        for (int i = 0; exclude[i]; i++) {
            if (strcmp(entry->d_name, exclude[i]) == 0) {
                skip = true;
                break;
            }
        }
        if (skip) continue;

        snprintf(src_path, sizeof(src_path), "%s/%s", src_dir, entry->d_name);
        snprintf(dest_path, sizeof(dest_path), "%s/%s", dest_dir, entry->d_name);

        if (entry->d_type == DT_DIR) {
            if (!create_directory(dest_path)) {
                continue;
            }
            int ret = copy_dir_recursive(src_path, dest_path);
            if (ret > 0) count += ret;
        } else {
            if (copy_file(src_path, dest_path))
                count++;
        }
    }
    closedir(dir);
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB,
            "[%s:%d] Copied %d items from %s to %s (with exclusions)\n",
            __FUNCTION__, __LINE__, count, src_dir, dest_dir);
    return count;
}

/* Read DCM_UPLOAD_LIST, copy listed directories to DCM_LOG_PATH, clear list.
 * Equivalent to script lines 1026-1032. */
static int process_dcm_upload_list(RuntimeContext* ctx)
{
    char list_path[MAX_PATH_LENGTH + sizeof("/dcm_upload")];
    snprintf(list_path, sizeof(list_path), "%s/dcm_upload", ctx->log_path);

    FILE* fp = fopen(list_path, "r");
    if (!fp) return 0;

    char line[MAX_PATH_LENGTH];
    int count = 0;

    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') line[len - 1] = '\0';
        if (strlen(line) == 0) continue;

        if (dir_exists(line)) {
            /* cp -R $line $DCM_LOG_PATH copies the directory itself, not just contents */
            const char* basename = strrchr(line, '/');
            basename = basename ? basename + 1 : line;

            char dest_subdir[MAX_PATH_LENGTH + MAX_PATH_LENGTH];
            int n = snprintf(dest_subdir, sizeof(dest_subdir), "%s/%s", ctx->dcm_log_path, basename);
            if (n < 0 || (size_t)n >= sizeof(dest_subdir)) {
                RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB,
                        "[%s:%d] Destination path too long, skipping: %s\n", __FUNCTION__, __LINE__, line);
                continue;
            }

            /* Skip duplicate entries */
            if (dir_exists(dest_subdir)) {
                continue;
            }
            if (!create_directory(dest_subdir)) {
                continue;
            }

            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB,
                    "[%s:%d] Copying batched logs from %s to %s\n", __FUNCTION__, __LINE__, line, dest_subdir);
            copy_dir_recursive(line, dest_subdir);
            count++;
        }
    }
    fclose(fp);

    // Always clear the upload list after reading (script: cat /dev/null > $DCM_UPLOAD_LIST)
    int fd = open(list_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) close(fd);

    if (count > 0) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB,
                "[%s:%d] Processed %d entries from DCM upload list\n",
                __FUNCTION__, __LINE__, count);
    }

    return count;
}

/**
 * @brief Setup phase for DCM strategy
 * 
 * Shell script equivalent (main flow lines 1022-1041 + uploadDCMLogs lines 698-705):
 * 1. Clean and recreate DCM_LOG_PATH
 * 2. Populate DCM_LOG_PATH: process DCM_UPLOAD_LIST + copy log files, or copy all files
 * 3. Check upload_flag
 * 4. Add timestamps to files in DCM_LOG_PATH
 */
static int dcm_setup(RuntimeContext* ctx, SessionState* session)
{
    if (!ctx) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Invalid context parameter\n", __FUNCTION__, __LINE__);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Starting setup phase\n", __FUNCTION__, __LINE__);

    // Clean and recreate DCM_LOG_PATH (script lines 961-965, 1023)
    if (dir_exists(ctx->dcm_log_path)) {
        remove_directory(ctx->dcm_log_path);
    }
    if (!create_directory(ctx->dcm_log_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB,
                "[%s:%d] Failed to create DCM_LOG_PATH: %s\n",
                __FUNCTION__, __LINE__, ctx->dcm_log_path);
        return -1;
    }

    // Populate DCM_LOG_PATH with log files (script main flow lines 1022-1041)
    if (ctx->upload_on_reboot == 1) {
        // copyAllFiles: copy LOG_PATH/* excluding dcm, PreviousLogs, PreviousLogs_backup
        copy_all_files_to_dcm(ctx->log_path, ctx->dcm_log_path);
    } else {
        // Copy current opt logs first, then batched directories
        copy_opt_logs_files(ctx->log_path, ctx->dcm_log_path);
    }

    // Check upload_flag from DCMSettings.conf (matches script behavior)
    if (!read_dcm_upload_flag()) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] DCM upload_flag is false, skipping DCM upload\n", 
                __FUNCTION__, __LINE__);
        return -1;  // Signal to skip upload
    }

    // Add timestamps to files already in DCM_LOG_PATH (before adding batched dirs)
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Adding timestamps to files in DCM_LOG_PATH\n", 
            __FUNCTION__, __LINE__);
    
    int ret = add_timestamp_to_files(ctx->dcm_log_path);
    if (ret != 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                "[%s:%d] Failed to add timestamps to some files\n", 
                __FUNCTION__, __LINE__);
    }

    // Copy batched directories AFTER timestamping (they already have timestamps)
    if (ctx->upload_on_reboot == 0) {
        process_dcm_upload_list(ctx);
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Setup phase complete\n", __FUNCTION__, __LINE__);

    return 0;
}

/**
 * @brief Archive phase for DCM strategy
 * 
 * Shell script equivalent (uploadDCMLogs lines 706-717):
 * - Collect PCAP files to DCM_LOG_PATH if mediaclient
 * - Create tar.gz archive from all files in DCM_LOG_PATH
 * - Sleep 60 seconds
 */
static int dcm_archive(RuntimeContext* ctx, SessionState* session)
{
    if (!ctx || !session) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Invalid parameters (ctx=%p, session=%p)\n", 
                __FUNCTION__, __LINE__, (void*)ctx, (void*)session);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Starting archive phase\n", __FUNCTION__, __LINE__);

    // Collect PCAP files directly to DCM_LOG_PATH if mediaclient
    if (ctx->include_pcap) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Collecting PCAP file to DCM_LOG_PATH\n", __FUNCTION__, __LINE__);
        int count = collect_pcap_logs(ctx, ctx->dcm_log_path);
        if (count > 0) {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                    "[%s:%d] Collected %d PCAP file\n", __FUNCTION__, __LINE__, count);
        }
    }

    // Create archive from DCM_LOG_PATH (files already have timestamps)
    int ret = create_archive(ctx, session, ctx->dcm_log_path);
    if (ret != 0) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Failed to create archive\n", __FUNCTION__, __LINE__);
        return -1;
    }
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Archive phase complete\n", __FUNCTION__, __LINE__);

    return 0;
}

/**
 * @brief Upload phase for DCM strategy
 * 
 * Shell script equivalent (uploadDCMLogs lines 718-732):
 * - Upload archive via HTTP
 * - Clear old packet captures
 */
static int dcm_upload(RuntimeContext* ctx, SessionState* session)
{
    if (!ctx || !session) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Invalid parameters (ctx=%p, session=%p)\n", 
                __FUNCTION__, __LINE__, (void*)ctx, (void*)session);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Starting upload phase\n", __FUNCTION__, __LINE__);

    // Construct full archive path using session archive filename
    char archive_path[MAX_PATH_LENGTH];
    if (!join_path(archive_path, sizeof(archive_path), 
                   ctx->dcm_log_path, session->archive_file)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Archive path too long\n", __FUNCTION__, __LINE__);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Uploading DCM logs: %s\n", 
            __FUNCTION__, __LINE__, archive_path);

    // Upload the archive (session->success is set by execute_upload_cycle)
    int ret = upload_archive(ctx, session, archive_path);

    // Clear old packet captures
    if (ctx->include_pcap) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Clearing old packet captures\n", __FUNCTION__, __LINE__);
        clear_old_packet_captures(ctx->log_path);
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Upload phase complete\n", __FUNCTION__, __LINE__);

    return ret;
}

/**
 * @brief Cleanup phase for DCM strategy
 * 
 * Shell script equivalent (uploadDCMLogs lines 735-737):
 * - Delete entire DCM_LOG_PATH directory
 * - No permanent backup created
 * - No timestamp removal (directory deleted anyway)
 */
static int dcm_cleanup(RuntimeContext* ctx, SessionState* session, bool upload_success)
{
    if (!ctx) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Invalid context parameter\n", __FUNCTION__, __LINE__);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Starting cleanup phase (upload_success=%d)\n", 
            __FUNCTION__, __LINE__, upload_success);

    // Delete entire DCM_LOG_PATH directory
    if (dir_exists(ctx->dcm_log_path)) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Removing DCM_LOG_PATH: %s\n", 
                __FUNCTION__, __LINE__, ctx->dcm_log_path);
        
        if (!remove_directory(ctx->dcm_log_path)) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                    "[%s:%d] Failed to remove DCM_LOG_PATH\n", 
                    __FUNCTION__, __LINE__);
            return -1;
        }
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] DCM: Cleanup phase complete. DCM_LOG_PATH removed.\n", 
            __FUNCTION__, __LINE__);

    return 0;
}



/* ==========================
   ONDEMAND Strategy Implementation
   ========================== */


/* Forward declarations */
static int ondemand_setup(RuntimeContext* ctx, SessionState* session);
static int ondemand_archive(RuntimeContext* ctx, SessionState* session);
static int ondemand_upload(RuntimeContext* ctx, SessionState* session);
static int ondemand_cleanup(RuntimeContext* ctx, SessionState* session, bool upload_success);

/* Handler definition */
const StrategyHandler ondemand_strategy_handler = {
    .setup_phase = ondemand_setup,
    .archive_phase = ondemand_archive,
    .upload_phase = ondemand_upload,
    .cleanup_phase = ondemand_cleanup
};

/**
 * @brief Setup phase for ONDEMAND strategy
 * 
 * Shell script equivalent (uploadLogOnDemand lines 747-763):
 * 1. Check if logs exist in LOG_PATH
 * 2. Create /tmp/log_on_demand
 * 3. Copy *.txt* and *.log* to temp directory
 * 4. Create PERM_LOG_PATH timestamp
 * 5. Log to lastlog_path
 * 6. Delete old tar file if exists
 */
static int ondemand_setup(RuntimeContext* ctx, SessionState* session)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Starting setup phase\n", __FUNCTION__, __LINE__);
    
    // Verify context
    RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB,
            "[%s:%d] Context in setup: ctx=%p, MAC='%s', device_type='%s'\n",
            __FUNCTION__, __LINE__, (void*)ctx,
            ctx ? ctx->mac_address : "(NULL CTX)",
            (ctx && strlen(ctx->device_type) > 0) ? ctx->device_type : "(empty/NULL)");

    // Check if LOG_PATH has .txt or .log files
    // Script uploadLogOnDemand lines 741-752:
    // ret=`ls $LOG_PATH/*.txt`
    // if [ ! $ret ]; then ret=`ls $LOG_PATH/*.log`
    if (!dir_exists(ctx->log_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] LOG_PATH does not exist: %s\n", __FUNCTION__, __LINE__, ctx->log_path);
        return -1;
    }

    if (!has_log_files(ctx->log_path)) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] No .txt or .log files in LOG_PATH, aborting\n", __FUNCTION__, __LINE__);
        emit_no_logs_ondemand();
        return -1;
    }

    // Create temp directory: /tmp/log_on_demand
    if (dir_exists(ONDEMAND_TEMP_DIR)) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                "[%s:%d] Temp directory already exists, cleaning: %s\n", 
                __FUNCTION__, __LINE__, ONDEMAND_TEMP_DIR);
        remove_directory(ONDEMAND_TEMP_DIR);
    }

    if (!create_directory(ONDEMAND_TEMP_DIR)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Failed to create temp directory: %s\n", 
                __FUNCTION__, __LINE__, ONDEMAND_TEMP_DIR);
        return -1;
    }

    // Copy log files from LOG_PATH to temp directory
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Copying logs from %s to %s\n", 
            __FUNCTION__, __LINE__, ctx->log_path, ONDEMAND_TEMP_DIR);

    int count = collect_logs(ctx, session, ONDEMAND_TEMP_DIR);
    if (count <= 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                "[%s:%d] No log files collected\n", __FUNCTION__, __LINE__);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Collected %d log files\n", __FUNCTION__, __LINE__, count);

    // Create timestamp for permanent log path (for logging purposes only)
    char timestamp[64];
    time_t now = time(NULL);
    struct tm tm_utc;
    size_t timestamp_len;
    if (gmtime_r(&now, &tm_utc) == NULL) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, "[%s:%d] Failed to get UTC time\n", __FUNCTION__, __LINE__);
        return -1;
    }
    timestamp_len = strftime(timestamp, sizeof(timestamp), "%m-%d-%y-%I-%M%p-logbackup", &tm_utc);
    if (timestamp_len == 0U) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB,
                "[%s:%d] Failed to format timestamp for permanent log path\n",
                __FUNCTION__, __LINE__);
        return -1;
    }

    char perm_log_path[MAX_PATH_LENGTH];
    int written = snprintf(perm_log_path, sizeof(perm_log_path), "%s/%s",
                          ctx->log_path, timestamp);
    
    if (written >= (int)sizeof(perm_log_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Permanent log path too long\n", __FUNCTION__, __LINE__);
        return -1;
    }

    // Log to lastlog_path file
    char lastlog_path_file[MAX_PATH_LENGTH];
    written = snprintf(lastlog_path_file, sizeof(lastlog_path_file), "%s/lastlog_path", 
                      ctx->telemetry_path);
    
    if (written >= (int)sizeof(lastlog_path_file)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Lastlog path file too long\n", __FUNCTION__, __LINE__);
        return -1;
    }

    FILE* fp = fopen(lastlog_path_file, "a");
    if (fp) {
        fprintf(fp, "%s\n", perm_log_path);
        fclose(fp);
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Logged to lastlog_path: %s\n", 
                __FUNCTION__, __LINE__, perm_log_path);
    }

    // Delete old tar file if exists
    char old_tar[MAX_PATH_LENGTH];
    snprintf(old_tar, sizeof(old_tar), "%s/%s", 
             ONDEMAND_TEMP_DIR, session->archive_file);
    
    if (file_exists(old_tar)) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Removing old tar file: %s\n", 
                __FUNCTION__, __LINE__, old_tar);
        remove_file(old_tar);
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Setup phase complete\n", __FUNCTION__, __LINE__);

    return 0;
}

/**
 * @brief Archive phase for ONDEMAND strategy
 * 
 * Shell script equivalent (uploadLogOnDemand lines 769-771):
 * - NO timestamp modification (files keep original names)
 * - Create tar.gz from all files in temp directory
 * - Sleep 2 seconds after tar creation
 */
static int ondemand_archive(RuntimeContext* ctx, SessionState* session)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Starting archive phase\n", __FUNCTION__, __LINE__);

    // Debug: verify context is valid
    RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB,
            "[%s:%d] Context before create_archive: ctx=%p, MAC='%s', device_type='%s'\n",
            __FUNCTION__, __LINE__, 
            (void*)ctx,
            (ctx && ctx->mac_address[0] != '\0') ? ctx->mac_address : "(NULL/INVALID)",
            (ctx && ctx->device_type[0] != '\0') ? ctx->device_type : "(empty/NULL)");

    // Create archive from temp directory (NO timestamp modification)
    int ret = create_archive(ctx, session, ONDEMAND_TEMP_DIR);
    
    RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB,
            "[%s:%d] After create_archive: ret=%d, session->archive_file='%s'\n",
            __FUNCTION__, __LINE__, ret, session ? session->archive_file : "(NULL SESSION)");
    if (ret != 0) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Failed to create archive\n", __FUNCTION__, __LINE__);
        return -1;
    }

    sleep(2);

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Archive phase complete\n", __FUNCTION__, __LINE__);

    return 0;
}

/**
 * @brief Upload phase for ONDEMAND strategy
 * 
 * Shell script equivalent (uploadLogOnDemand lines 772-784):
 * - Upload via HTTP if uploadLog is true
 * - Handle upload result and set maintenance_error_flag
 */
static int ondemand_upload(RuntimeContext* ctx, SessionState* session)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Starting upload phase\n", __FUNCTION__, __LINE__);

    // Check if upload is enabled
    if (!ctx->flag) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Upload flag is false, skipping upload\n", 
                __FUNCTION__, __LINE__);
        return 0;
    }

    // Construct full archive path
    RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB,
            "[%s:%d] session->archive_file='%s'\n",
            __FUNCTION__, __LINE__, session->archive_file);
    
    char archive_path[MAX_PATH_LENGTH];
    snprintf(archive_path, sizeof(archive_path), "%s/%s", 
             ONDEMAND_TEMP_DIR, session->archive_file);

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Uploading archive: %s\n", 
            __FUNCTION__, __LINE__, archive_path);

    // Upload the archive (session->success is set by execute_upload_cycle)
    int ret = upload_archive(ctx, session, archive_path);
    
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Upload phase complete (result=%d)\n", 
            __FUNCTION__, __LINE__, ret);

    return ret;
}

/**
 * @brief Cleanup phase for ONDEMAND strategy
 * 
 * Shell script equivalent (uploadLogOnDemand lines 789-795):
 * - Delete tar file from temp directory
 * - Delete entire temp directory
 * - Original logs in LOG_PATH remain untouched
 */
static int ondemand_cleanup(RuntimeContext* ctx, SessionState* session, bool upload_success)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Starting cleanup phase (upload_success=%d)\n", 
            __FUNCTION__, __LINE__, upload_success);

    // Delete tar file
    char tar_path[MAX_PATH_LENGTH];
    snprintf(tar_path, sizeof(tar_path), "%s/%s", 
             ONDEMAND_TEMP_DIR, session->archive_file);

    if (file_exists(tar_path)) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Removing tar file: %s\n", 
                __FUNCTION__, __LINE__, tar_path);
        remove_file(tar_path);
    }

    // Delete entire temp directory
    if (dir_exists(ONDEMAND_TEMP_DIR)) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Removing temp directory: %s\n", 
                __FUNCTION__, __LINE__, ONDEMAND_TEMP_DIR);
        
        if (!remove_directory(ONDEMAND_TEMP_DIR)) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                    "[%s:%d] Failed to remove temp directory\n", 
                    __FUNCTION__, __LINE__);
            return -1;
        }
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] ONDEMAND: Cleanup phase complete. Original logs preserved in %s\n", 
            __FUNCTION__, __LINE__, ctx->log_path);

    return 0;
}



/* ==========================
   REBOOT Strategy Implementation
   ========================== */


/* Forward declarations */
static int reboot_setup(RuntimeContext* ctx, SessionState* session);
static int reboot_archive(RuntimeContext* ctx, SessionState* session);
static int reboot_upload(RuntimeContext* ctx, SessionState* session);
static int reboot_cleanup(RuntimeContext* ctx, SessionState* session, bool upload_success);

/* Static storage for permanent log path (used across phases) */
static char perm_log_path_storage[MAX_PATH_LENGTH] = {0};

/* Handler definition */
const StrategyHandler reboot_strategy_handler = {
    .setup_phase = reboot_setup,
    .archive_phase = reboot_archive,
    .upload_phase = reboot_upload,
    .cleanup_phase = reboot_cleanup
};

/**
 * @brief Setup phase for REBOOT/NON_DCM strategy
 * 
 * Shell script equivalent (uploadLogOnReboot lines 820-848):
 * 1. Check system uptime, sleep 330s if < 900s
 * 2. Delete old backups (3+ days old)
 * 3. Create PERM_LOG_PATH timestamp
 * 4. Log to lastlog_path
 * 5. Delete old tar file
 * 6. Add timestamps to all files in PREV_LOG_PATH
 */
static int reboot_setup(RuntimeContext* ctx, SessionState* session)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Starting setup phase\n", __FUNCTION__, __LINE__);

	/* backup_logs gate (REQ-SYNC-001).
     * backup_logs writes BACKUP_LOGS_DONE_FLAG when PreviousLogs are fully assembled.
     * telemetry already waited for this sentinel before grepping PreviousLogs, so it
     * should be present by now.  If absent, the log set is incomplete — abort and let
     * the next scheduled upload attempt pick it up once backup_logs finishes. */
    {
        struct stat st_bl;
        if (stat(BACKUP_LOGS_DONE_FLAG, &st_bl) != 0) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] backup_logs not done (%s absent); aborting upload\n", __FUNCTION__, __LINE__, BACKUP_LOGS_DONE_FLAG);
            return -1;
        }
		else {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d]  backup_logs sentinel detected. Proceeding.\n", __FUNCTION__, __LINE__);
        }
    }

	/* NTP sync check (REQ-SYNC-002).
     * If STT_FLAG is absent the system clock was not set from NTP this boot.
     * In that case query the network stack: if internet is reachable, read the
     * last-known-good time from systimemgr's clock file and store it in
     * ctx->archive_ref_time so archive filenames use a meaningful timestamp.
     * If internet is not reachable we annotate the session and continue — the
     * upload must not be blocked by a missing time source. */
    {
        struct stat st_ntp;
        if (stat(STT_FLAG, &st_ntp) != 0) {
            bool connected = check_internet_connectivity();

            if (connected) {
                RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] NTP absent but internet available; applying last-known-good time\n", __FUNCTION__, __LINE__);
                ctx->archive_ref_time = apply_ntp_fallback_time();
            } else {
                RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] NTP absent and no internet; proceeding with current system time\n", __FUNCTION__, __LINE__);
            }
        }
		else {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] NTP sync sentinel detected. Proceeding.\n", __FUNCTION__, __LINE__);
        }
    }

	// Wait for reboot reason sentinel.
    // Poll first — update-prev-reboot-info normally runs at boot and should already
    // be done by now.  Only if the sentinel is still absent after the full timeout
    // do we write the trigger file to nudge reboot-manager into a retry.
    {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Waiting for reboot reason sentinel %s (timeout %us)\n", __FUNCTION__, __LINE__, PATH_FLAG_INVOCATION, REBOOT_POLL_TIMEOUT_S);

		if (wait_for_reboot_reason() != 0) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] Reboot reason sentinel not present after %us. trigger to request immediate update.\n", __FUNCTION__, __LINE__, REBOOT_POLL_TIMEOUT_S);
            trigger_reboot_info_update();
        } else {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Reboot reason sentinel detected. Proceeding.\n", __FUNCTION__, __LINE__);
        }
    }

	/* Wait for telemetry previous-log grep completion sentinel (REQ-SYNC-003).
     * Telemetry writes TELEMETRY_PREVLOGS_DONE_FLAG after it finishes grepping
     * PreviousLogs.  Uploading before this sentinel appears could cause telemetry
     * to lose data from the previous boot.  This is a soft gate — on timeout the
     * upload still proceeds and the session is annotated. */
    {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Waiting for telemetry prevlogs sentinel %s (timeout %us)\n", __FUNCTION__, __LINE__, TELEMETRY_PREVLOGS_DONE_FLAG, TELEMETRY_PREVLOGS_TIMEOUT_S);

        if (wait_for_telemetry_prevlogs_done() != 0) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] Telemetry prevlogs sentinel not present after %us , proceeding without telemetry sync\n", __FUNCTION__, __LINE__, TELEMETRY_PREVLOGS_TIMEOUT_S);
        } else {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Telemetry prevlogs sentinel detected. Proceeding.\n", __FUNCTION__, __LINE__);
        }
    }

    // Check if PREV_LOG_PATH exists and has .txt or .log files
	// Script uploadLogOnReboot lines 805-816:
    // ret=`ls $PREV_LOG_PATH/*.txt`
    // if [ ! $ret ]; then ret=`ls $PREV_LOG_PATH/*.log`
    if (!dir_exists(ctx->prev_log_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] PREV_LOG_PATH does not exist: %s\n", 
                __FUNCTION__, __LINE__, ctx->prev_log_path);
        return -1;
    }

    if (!has_log_files(ctx->prev_log_path)) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] No .txt or .log files in PREV_LOG_PATH, aborting\n", __FUNCTION__, __LINE__);
        emit_no_logs_reboot(ctx);
        return -1;
    }
    // Clean up old log backup directories (older than 3 days)
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] Cleaning old log backup directories (3+ days)\n", __FUNCTION__, __LINE__);
    int removed_dirs = cleanup_old_log_backups(ctx->log_path, 3);
    if (removed_dirs > 0) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, "[%s:%d] Removed %d old log backup directories\n", __FUNCTION__, __LINE__, removed_dirs);
    } else {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, "[%s:%d] No old log backup directories removed\n", __FUNCTION__, __LINE__);
    }
    
    // Create timestamp for permanent log path
    char timestamp[64];
    time_t now = (ctx->archive_ref_time > 0) ? ctx->archive_ref_time : time(NULL);
    struct tm tm_utc;
    size_t timestamp_len;
    if (gmtime_r(&now, &tm_utc) == NULL) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, "[%s:%d] Failed to get UTC time\n", __FUNCTION__, __LINE__);
        return -1;
    }
    timestamp_len = strftime(timestamp, sizeof(timestamp), "%m-%d-%y-%I-%M%p-logbackup", &tm_utc);
    if (timestamp_len == 0U) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, "[%s:%d] Failed to format timestamp for permanent log path\n", __FUNCTION__, __LINE__);
        return -1;
    }

    char perm_log_path[MAX_PATH_LENGTH];
    int written = snprintf(perm_log_path, sizeof(perm_log_path), "%s/%s", 
                          ctx->log_path, timestamp);
    
    if (written >= (int)sizeof(perm_log_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Permanent log path too long\n", __FUNCTION__, __LINE__);
        return -1;
    }

    // Store for use in cleanup phase
    strncpy(perm_log_path_storage, perm_log_path, sizeof(perm_log_path_storage) - 1);
    perm_log_path_storage[sizeof(perm_log_path_storage) - 1] = '\0';

    // Log to lastlog_path
    char lastlog_path_file[MAX_PATH_LENGTH];
    written = snprintf(lastlog_path_file, sizeof(lastlog_path_file), "%s/lastlog_path", 
                      ctx->telemetry_path);
    
    if (written >= (int)sizeof(lastlog_path_file)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Lastlog path file too long\n", __FUNCTION__, __LINE__);
        return -1;
    }

    FILE* fp = fopen(lastlog_path_file, "a");
    if (fp) {
        fprintf(fp, "%s\n", perm_log_path);
        fclose(fp);
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Logged to lastlog_path: %s\n", 
                __FUNCTION__, __LINE__, perm_log_path);
    }

    // Delete old tar file if exists
    char old_tar[MAX_PATH_LENGTH];
    written = snprintf(old_tar, sizeof(old_tar), "%s/logs.tar.gz", ctx->prev_log_path);
    
    if (written >= (int)sizeof(old_tar)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Old tar path too long\n", __FUNCTION__, __LINE__);
        return -1;
    }
    
    if (file_exists(old_tar)) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Removing old tar file: %s\n", 
                __FUNCTION__, __LINE__, old_tar);
        remove_file(old_tar);
    }

	// Copy backup_logs log file to PREV_LOG_PATH and LOG_PATH for inclusion in upload
    if (file_exists(BACKUP_LOGS_LOG_FILE)) {
        char dest_prev[MAX_PATH_LENGTH];
        char dest_log[MAX_PATH_LENGTH];
        int w1 = snprintf(dest_prev, sizeof(dest_prev), "%s/backup_logs.log.0",ctx->prev_log_path);
        int w2 = snprintf(dest_log, sizeof(dest_log), "%s/backup_logs.log.0", ctx->log_path);

        if (w1 < (int)sizeof(dest_prev)) {
            if (copy_file(BACKUP_LOGS_LOG_FILE, dest_prev)) {
                RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, "[%s:%d] Copied %s to %s\n", __FUNCTION__, __LINE__, BACKUP_LOGS_LOG_FILE, dest_prev);
            } else {
                RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] Failed to copy %s to %s\n", __FUNCTION__, __LINE__, BACKUP_LOGS_LOG_FILE, dest_prev);
            }
        }

        if (w2 < (int)sizeof(dest_log)) {
            if (copy_file(BACKUP_LOGS_LOG_FILE, dest_log)) {
                RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, "[%s:%d] Copied %s to %s\n", __FUNCTION__, __LINE__, BACKUP_LOGS_LOG_FILE, dest_log);
            } else {
                RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] Failed to copy %s to %s\n", __FUNCTION__, __LINE__, BACKUP_LOGS_LOG_FILE, dest_log);
            }
        }

        // Remove original after copies
        remove_file(BACKUP_LOGS_LOG_FILE);
    }

    // Add timestamps to all files in PREV_LOG_PATH
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Adding timestamps to files in PREV_LOG_PATH\n", 
            __FUNCTION__, __LINE__);
    
    int ret = add_timestamp_to_files(ctx->prev_log_path);
    if (ret != 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                "[%s:%d] Failed to add timestamps to some files\n", 
                __FUNCTION__, __LINE__);
        // Continue anyway, not critical
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Setup phase complete\n", __FUNCTION__, __LINE__);

    return 0;
}

/**
 * @brief Archive phase for REBOOT/NON_DCM strategy
 * 
 * Shell script equivalent (uploadLogOnReboot lines 853-869):
 * - Collect PCAP files to PREV_LOG_PATH if mediaclient
 * - Create tar.gz archive from PREV_LOG_PATH
 * - Sleep 60 seconds
 */
static int reboot_archive(RuntimeContext* ctx, SessionState* session)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Starting archive phase\n", __FUNCTION__, __LINE__);

    // Collect PCAP files directly to PREV_LOG_PATH if mediaclient
    if (ctx->include_pcap) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Collecting PCAP file to PREV_LOG_PATH\n", __FUNCTION__, __LINE__);
        int count = collect_pcap_logs(ctx, ctx->prev_log_path);
        if (count > 0) {
            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                    "[%s:%d] Collected %d PCAP file\n", __FUNCTION__, __LINE__, count);
        }
    }
    
    // Create archive from PREV_LOG_PATH (files already have timestamps)
    int ret = create_archive(ctx, session, ctx->prev_log_path);
    if (ret != 0) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Failed to create archive\n", __FUNCTION__, __LINE__);
        return -1;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Archive phase complete\n", __FUNCTION__, __LINE__);
    return 0;
}

/**
 * @brief Upload phase for REBOOT/NON_DCM strategy
 * 
 * Shell script equivalent (uploadLogOnReboot lines 853-890):
 * - Check reboot reason and RFC settings
 * - Upload main logs if allowed
 * - Upload DRI logs if directory exists
 * - Clear old packet captures
 */
static int reboot_upload(RuntimeContext* ctx, SessionState* session)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Starting upload phase\n", __FUNCTION__, __LINE__);
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] UploadOnReboot set to %s\n", __FUNCTION__, __LINE__, ctx->upload_on_reboot ? "true" : "false");

    // Check reboot reason and RFC settings (matches script logic)
    // Script: if [ "$uploadLog" == "true" ] || [ -z "$reboot_reason" -a "$DISABLE_UPLOAD_LOGS_UNSHEDULED_REBOOT" == "false" ]
    // Note: When DCM_FLAG=0 (Non-DCM), script ALWAYS passes "true" regardless of UploadOnReboot value
    //       When DCM_FLAG=1 (DCM mode), upload_on_reboot determines the behavior
    bool should_upload = false;
    const char* reboot_info_path = "/opt/secure/reboot/previousreboot.info";
    
    // Non-DCM mode (DCM_FLAG=0): Always upload (script line 999: uploadLogOnReboot true)
    if (ctx->dcm_flag == 0) {
        should_upload = true;
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Non-DCM mode (dcm_flag=0), will always upload logs\n", 
                __FUNCTION__, __LINE__);
    }
    else {
        // Check reboot reason file for scheduled reboot (grep -i "Scheduled Reboot\|MAINTENANCE_REBOOT")
        bool is_scheduled_reboot = false;
        FILE* reboot_file = fopen(reboot_info_path, "r");
        if (reboot_file) {
            char line[512];
            while (fgets(line, sizeof(line), reboot_file)) {
                // Look for "Scheduled Reboot" or "MAINTENANCE_REBOOT" (case insensitive)
                if (strcasestr(line, "Scheduled Reboot") || strcasestr(line, "MAINTENANCE_REBOOT")) {
		            RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] reboot_reason: %s \n", __FUNCTION__, __LINE__,line);
                    is_scheduled_reboot = true;
                    break;
                }
            }
            fclose(reboot_file);
        } else {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, "[%s:%d] Could not open reboot reason file: %s\n", __FUNCTION__, __LINE__, reboot_info_path);
        }
        
        // Get RFC setting for unscheduled reboot upload via RBUS
        bool disable_unscheduled_upload = false;
        if (!rbus_get_bool_param("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.UploadLogsOnUnscheduledReboot.Disable",
                                &disable_unscheduled_upload)) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                    "[%s:%d] Failed to get UploadLogsOnUnscheduledReboot.Disable RFC, assuming false\n", 
                    __FUNCTION__, __LINE__);
            disable_unscheduled_upload = false;
        }
        
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, "[%s:%d] uploadLog:%s and UploadLogsOnUnscheduledReboot.Disable RFC: %s\n", __FUNCTION__, __LINE__, ctx->upload_on_reboot ? "true" : "false", disable_unscheduled_upload ? "true" : "false");
        
        // Upload if upload_on_reboot is enabled, OR if the reboot is unscheduled
        // and the UploadLogsOnUnscheduledReboot.Disable RFC does not disable it.
        // Script logic for the unscheduled reboot path:
        // [ -z "$reboot_reason" -a "$DISABLE_UPLOAD_LOGS_UNSHEDULED_REBOOT" == "false" ]
        if ( ctx->upload_on_reboot==1 || (!is_scheduled_reboot && !disable_unscheduled_upload)) {
            should_upload = true;
        }
    }

	// Construct full archive path using session archive filename
    char archive_path[MAX_PATH_LENGTH];
    int written = snprintf(archive_path, sizeof(archive_path), "%s/%s", ctx->prev_log_path, session->archive_file);
    
    if (written >= (int)sizeof(archive_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Archive path too long\n", __FUNCTION__, __LINE__);
        return -1;
    }
    
    if (!should_upload) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Upload not allowed based on reboot reason and RFC settings\n", 
                __FUNCTION__, __LINE__);
		strncpy(session->archive_file, archive_path, sizeof(session->archive_file) - 1);
		session->archive_file[sizeof(session->archive_file) - 1] = '\0';
        emit_upload_aborted();
        return 0;
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Uploading main logs: %s\n", 
            __FUNCTION__, __LINE__, archive_path);

    // Upload main logs (session->success is set by execute_upload_cycle)
    int ret = upload_archive(ctx, session, archive_path);
    
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Main log upload complete (result=%d)\n", 
            __FUNCTION__, __LINE__, ret);

    // Upload DRI logs if directory exists (using separate session to avoid state corruption)
    if (ctx->include_dri && dir_exists(ctx->dri_log_path)) {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] DRI log directory exists, uploading DRI logs\n", 
                __FUNCTION__, __LINE__);

        // Upload DRI logs using separate session state
        SessionState dri_session = *session;  // Copy current session config
        dri_session.direct_attempts = 0;       // Reset attempt counters
        dri_session.codebig_attempts = 0;

        // Create DRI archive (output goes to ctx->dri_log_path)
        int dri_ret = create_dri_archive(ctx, &dri_session, ctx->dri_log_path);

        if (dri_ret == 0) {
            // Construct full archive path from dri_log_path + generated filename
            char dri_archive[MAX_PATH_LENGTH];
            int written = snprintf(dri_archive, sizeof(dri_archive), "%s/%s", ctx->dri_log_path, dri_session.archive_file);

            if (written >= (int)sizeof(dri_archive)) {
                RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, "[%s:%d] DRI archive path too long\n", __FUNCTION__, __LINE__);
            } else {
                dri_ret = upload_archive(ctx, &dri_session, dri_archive);
            
                // Send telemetry for DRI upload (matches script lines 883, 886)
                // Script sends SYST_INFO_PDRILogUpload for both success and failure
                t2_count_notify("SYST_INFO_PDRILogUpload");
                
                if (dri_ret == 0) {
                    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                            "[%s:%d] DRI log upload succeeded, removing DRI directory\n", 
                            __FUNCTION__, __LINE__);
                    remove_directory(ctx->dri_log_path);
                } else {
                    RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                            "[%s:%d] DRI log upload failed\n", __FUNCTION__, __LINE__);
                }
            
                // Clean up DRI archive
                remove_file(dri_archive);
            }
        }
    }

    // Clear old packet captures
    if (ctx->include_pcap) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Clearing old packet captures\n", __FUNCTION__, __LINE__);
        clear_old_packet_captures(ctx->log_path);
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Upload phase complete\n", __FUNCTION__, __LINE__);

    return ret;
}

/**
 * @brief Cleanup phase for REBOOT/NON_DCM strategy
 * 
 * Shell script equivalent (uploadLogOnReboot lines 893-906):
 * - Always runs (regardless of upload success)
 * - Delete tar file
 * - Remove timestamps from filenames (restore original names)
 * - Create permanent backup directory
 * - Move all files to permanent backup
 * - Clean PREV_LOG_PATH
 */
static int reboot_cleanup(RuntimeContext* ctx, SessionState* session, bool upload_success)
{
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Starting cleanup phase (upload_success=%d)\n", 
            __FUNCTION__, __LINE__, upload_success);

    sleep(5);

    // Delete tar file
    if (file_exists(session->archive_file)) {
        RDK_LOG(RDK_LOG_DEBUG, LOG_UPLOADSTB, 
                "[%s:%d] Removing tar file: %s\n", 
                __FUNCTION__, __LINE__, session->archive_file);
        remove_file(session->archive_file);
    }

    // Remove timestamps from filenames (restore original names)
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Removing timestamps from filenames\n", __FUNCTION__, __LINE__);
    
    int ret = remove_timestamp_from_files(ctx->prev_log_path);
    if (ret != 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                "[%s:%d] Failed to remove timestamps from some files\n", 
                __FUNCTION__, __LINE__);
        // Continue anyway
    }

    // Get permanent backup path (stored in setup phase)
    const char* perm_log_path = perm_log_path_storage;

    // Create permanent backup directory
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Creating permanent backup directory: %s\n", 
            __FUNCTION__, __LINE__, perm_log_path);
    
    if (!create_directory(perm_log_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] Failed to create permanent backup directory\n", 
                __FUNCTION__, __LINE__);
        return -1;
    }

    // Move all files from PREV_LOG_PATH to permanent backup
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Moving files to permanent backup\n", __FUNCTION__, __LINE__);
    
    ret = move_directory_contents(ctx->prev_log_path, perm_log_path);
    if (ret != 0) {
        RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                "[%s:%d] Failed to move some files to permanent backup\n", 
                __FUNCTION__, __LINE__);
    }

    // Clean PREV_LOG_PATH
    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] Cleaning PREV_LOG_PATH\n", __FUNCTION__, __LINE__);
    
    clean_directory(ctx->prev_log_path);

    // Recreate PREV_LOG_BACKUP_PATH for next boot cycle
    // Script lines 900-902: rm -rf + mkdir -p PREV_LOG_BACKUP_PATH
    // PREV_LOG_BACKUP_PATH = $LOG_PATH/PreviousLogs_backup/
    char prev_log_backup_path[MAX_PATH_LENGTH];
    int written = snprintf(prev_log_backup_path, sizeof(prev_log_backup_path), "%s/PreviousLogs_backup", 
                      ctx->log_path);
    
    if (written >= (int)sizeof(prev_log_backup_path)) {
        RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                "[%s:%d] PREV_LOG_BACKUP_PATH too long\n", __FUNCTION__, __LINE__);
    } else {
        RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
                "[%s:%d] Recreating PREV_LOG_BACKUP_PATH for next boot: %s\n", 
                __FUNCTION__, __LINE__, prev_log_backup_path);
        
        if (dir_exists(prev_log_backup_path)) {
            remove_directory(prev_log_backup_path);
        }
        
        if (!create_directory(prev_log_backup_path)) {
            RDK_LOG(RDK_LOG_WARN, LOG_UPLOADSTB, 
                    "[%s:%d] Failed to create PREV_LOG_BACKUP_PATH\n", __FUNCTION__, __LINE__);
        }
    }

    // If DCM mode with upload_on_reboot=false, add permanent path to DCM batch list
    // Script line 1019: echo $PERM_LOG_PATH >> $DCM_UPLOAD_LIST
    if (ctx->dcm_flag == 1 && ctx->upload_on_reboot == 0) {
        char dcm_upload_list[MAX_PATH_LENGTH];
        int written = snprintf(dcm_upload_list, sizeof(dcm_upload_list), "%s/dcm_upload", ctx->log_path);
        
        if (written >= (int)sizeof(dcm_upload_list)) {
            RDK_LOG(RDK_LOG_ERROR, LOG_UPLOADSTB, 
                    "[%s:%d] DCM upload list path too long\n", __FUNCTION__, __LINE__);
        } else {
            FILE* fp = fopen(dcm_upload_list, "a");
            if (fp) {
                fprintf(fp, "%s\n", perm_log_path);
                fclose(fp);
            }
        }
    }

    RDK_LOG(RDK_LOG_INFO, LOG_UPLOADSTB, 
            "[%s:%d] REBOOT/NON_DCM: Cleanup phase complete. Logs backed up to: %s\n", 
            __FUNCTION__, __LINE__, perm_log_path);

    return 0;
}


#ifdef GTEST_ENABLE
int (*getGetJsonRpc(void))(char *, DownloadData *)
{
    return &getJsonRpc;
}

bool (*getReadDcmUploadFlag(void))(void)
{
    return &read_dcm_upload_flag;
}

int (*getDcmSetup(void))(RuntimeContext*, SessionState*)
{
    return &dcm_setup;
}

int (*getDcmArchive(void))(RuntimeContext*, SessionState*)
{
    return &dcm_archive;
}

int (*getDcmUpload(void))(RuntimeContext*, SessionState*)
{
    return &dcm_upload;
}

int (*getDcmCleanup(void))(RuntimeContext*, SessionState*, bool)
{
    return &dcm_cleanup;
}

int (*getOndemandSetup(void))(RuntimeContext*, SessionState*)
{
    return &ondemand_setup;
}

int (*getOndemandArchive(void))(RuntimeContext*, SessionState*)
{
    return &ondemand_archive;
}

int (*getOndemandUpload(void))(RuntimeContext*, SessionState*)
{
    return &ondemand_upload;
}

int (*getOndemandCleanup(void))(RuntimeContext*, SessionState*, bool)
{
    return &ondemand_cleanup;
}

int (*getRebootSetup(void))(RuntimeContext*, SessionState*)
{
    return &reboot_setup;
}

int (*getRebootArchive(void))(RuntimeContext*, SessionState*)
{
    return &reboot_archive;
}

int (*getRebootUpload(void))(RuntimeContext*, SessionState*)
{
    return &reboot_upload;
}

int (*getRebootCleanup(void))(RuntimeContext*, SessionState*, bool)
{
    return &reboot_cleanup;
}

int (*getCopyOptLogsFiles(void))(const char*, const char*)
{
    return &copy_opt_logs_files;
}

int (*getCopyDirRecursive(void))(const char*, const char*)
{
    return &copy_dir_recursive;
}

int (*getCopyAllFilesToDcm(void))(const char*, const char*)
{
    return &copy_all_files_to_dcm;
}

int (*getProcessDcmUploadList(void))(RuntimeContext*)
{
    return &process_dcm_upload_list;
}
#endif
