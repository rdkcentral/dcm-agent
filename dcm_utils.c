/*
 * If not stated otherwise in this file or this component's LICENSE
 * file the following copyright and licenses apply:

 * Copyright 2024 Comcast Cable Communications Management, LLC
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
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <dirent.h>
#include <errno.h>
#include "rdk_logger.h"

#include "dcm_types.h"
#include "dcm_utils.h"
#include "dcm_parseconf.h"

#ifdef RDK_LOGGER_ENABLED
INT32  g_rdk_logger_enabled = 0;
#endif

#define IARM_BUS_DCM_NAME "DCM"

void DCMLOGInit()
{
#ifdef RDK_LOGGER_ENABLED
     // Initialize RDK Logger
#if !defined(RDKC)
    rdk_LogOutput_File filelog;
    strncpy(filelog.fileName, "dcmscript.log", sizeof(filelog.fileName)-1);
    filelog.fileName[sizeof(filelog.fileName) - 1] = '\0';
    strncpy(filelog.fileLocation, "/opt/logs/", sizeof(filelog.fileLocation)-1);
    filelog.fileLocation[sizeof(filelog.fileLocation) - 1] = '\0';

    /* Extended initialization with programmatic configuration */
    rdk_logger_ext_config_t config = {
        .pModuleName = "LOG.RDK.DCM",     /* Module name */
        .loglevel = RDK_LOG_INFO,         /* Default log level */
        //.output = RDKLOG_OUTPUT_FILE,
        .output = RDKLOG_OUTPUT_CONSOLE,
        .format = RDKLOG_FORMAT_WITH_TS,  /* Timestamped format */
        .pFilePolicy =  NULL        /* using file output */
    };

    if (rdk_logger_ext_init(&config) != RDK_SUCCESS) {
        printf("UPLOADSTB : ERROR - Extended logger init failed\n");
    }
    else {
        g_rdk_logger_enabled = 1;
    }
#else
    /* RDKC platforms with an older rdk-logger (e.g. RDKC's 2.4.0) do not
     * provide the extended programmatic-config API: rdk_logger_ext_config_t
     * there is a file-rotation struct and RDKLOG_OUTPUT_CONSOLE/
     * RDKLOG_FORMAT_WITH_TS are absent. Fall back to the standard debug.ini
     * init only for legacy RDKC builds, matching the guard already used in
     * backup_logs.c and usb_log_utils.c. */
    if (0 != rdk_logger_init(DEBUG_INI_NAME)) {
        printf("DCM : ERROR - Logger init failed\n");
    }
    else {
        g_rdk_logger_enabled = 1;
    }
#endif

#endif
}

/** @brief This Function checks if the file present or not.
 *
 *  @param[in]  file_name  file path
 *
 *  @return  Returns the status of the operation.
 *  @retval  Returns DCM_SUCCESS if present, DCM_FAILURE otherwise.
 */
INT32 dcmUtilsFilePresentCheck(const INT8 *file_name)
{
    INT32 ret = DCM_SUCCESS;
    if(file_name == NULL) {
        DCMError("Invalid Parameter\n");
        return DCM_FAILURE;
    }
    struct stat sfile;
    memset(&sfile, '\0', sizeof(sfile));

    if(stat(file_name, &sfile)) {
        return DCM_FAILURE;
    }

    return ret;
}

/** @brief This Function executes the system command and copies the output.
 *
 *  @param[in]  cmd  command to be executed
 *  @param[out] out  Output buffer
 *  @param[in]  len  Output buffer length
 *
 *  @return  None.
 *  @retval  None.
 */
VOID dcmUtilsCopyCommandOutput (INT8 *cmd, INT8 *out, INT32 len)
{
    FILE *fp;

    if(out != NULL)
        out[0] = 0;

    if((cmd == NULL) || (cmd[0] == '\0')) {
        DCMError("Invalid command, not executing\n");
        return;
    }

     /* Reject classic shell command-chaining/substitution operators so a
     * corrupted or attacker-influenced cmd can never run more than the
     * single intended command. Redirection operators ('>', '<', '&') are
     * intentionally still allowed since the production caller in dcm.c
     * relies on them (e.g. "... >> file 2>&1"). */
    if((strpbrk(cmd, ";|`\n") != NULL) ||
       (strstr(cmd, "$(") != NULL) ||
       (strstr(cmd, "&&") != NULL) ||
       (strstr(cmd, "||") != NULL)) {
        DCMError("Command not allowed: %s\n", cmd);
        return;
    }

    fp = popen (cmd, "r");
    if (fp) {
        if(out) {
            if (fgets (out, len, fp) != NULL) {
                size_t str_len = strlen (out);
                if ((str_len > 0) && (out[str_len - 1] == '\n'))
                    out[str_len - 1] = 0;
            }
        }
        pclose (fp);
    }
    else {
        DCMWarn("Failed to run the command: %s\n", cmd);
    }
}

/** @brief This Function executes the system command.
 *
 *  @param[in]  cmd  command to be executed
 *
 *  @return  Returns the status of the operation.
 *  @retval  Returns DCM_SUCCESS on success, DCM_FAILURE otherwise.
 */
INT32 dcmUtilsSysCmdExec(INT8 *cmd)
{
    INT32 ret = DCM_SUCCESS;

    if (cmd == NULL) {
        DCMError("parameter is NULL\n");
        return DCM_FAILURE;
    }

    dcmUtilsCopyCommandOutput(cmd, NULL, 0);

    return ret;
}

/** @brief This Function checks if daemon is already running or not.
 *
 *  @param[in]  None
 *
 *  @return  Returns the status of the daemon.
 *  @retval  Returns DCM_SUCCESS if daemon not running, DCM_FAILURE otherwise.
 */
INT32 dcmUtilsCheckDaemonStatus()
{
    FILE *fp = NULL;
    INT8 PID[32];
    INT8 filePath[64];

    fp = fopen(DCM_PID_FILE, "r");

    if (NULL != fp) {
        /* exit if an instance is already running */
        fgets(PID, sizeof(PID), fp);
        fclose(fp);

        snprintf(filePath, sizeof(filePath), "/proc/%s", PID);

        if (dcmUtilsFilePresentCheck(filePath) == 0) {
            DCMWarn("Daemon is already running %s\n", filePath);
            return DCM_FAILURE;
        }
        DCMInfo("pid file not present %s\n", filePath);
    }

    DCMInfo("Opening new pid file\n");
    int fd = open(DCM_PID_FILE,
              O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW,
              0600);

    if(fd < 0) {
        DCMWarn("Failed to open PID file %s\n", DCM_PID_FILE);
        return DCM_FAILURE;
    }
    fp = fdopen(fd, "w");
    if(fp == NULL) {
        close(fd);
        return DCM_FAILURE;
    }

    fprintf(fp, "%d", getpid());
    fclose(fp);

    return DCM_SUCCESS;
}

/** @brief This Function removes the dcm PID file.
 *
 *  @param[in]  None
 *
 *  @return  None.
 *  @retval  None.
 */
VOID dcmUtilsRemovePIDfile()
{
    FILE *fp = NULL;

    fp = fopen(DCM_PID_FILE, "r");
    if(fp) {
        fclose(fp);
        errno = 0;
        if (remove(DCM_PID_FILE) != 0) {
            if (errno != ENOENT) {      
                DCMError("Failed to remove PID file: %s errno=%d (%s)\n",
                         DCM_PID_FILE, errno, strerror(errno));
            }
        }
    }
}

/** @brief This Function sends events to MM using IARM bus.
 *
 *  @param[in]  status Event Status
 *
 *  @return  Returns the status of the operation.
 *  @retval  Returns DCM_SUCCESS on success, DCM_FAILURE otherwise.
 */
INT32 dcmIARMEvntSend(INT32 status)
{
    INT32 ret = DCM_SUCCESS;
    return ret;
}


/**
 * @brief Fetch the value of a given entry from a file (simple key=value format).
 *
 * This function searches for a line in the form "key=value" within the specified file and returns
 * a heap-allocated string containing the associated value for the given key.
 *
 * @param[in] fileName      Path to the file to search (must not be NULL).
 * @param[in] searchEntry   Entry key to search for (must not be NULL).
 *
 * @return  Pointer to a heap-allocated string containing the entry value (must be freed by the caller),
 *          or NULL if the entry is not found or if an error occurs.
 *
 * @note This function expects:
 *       - The file contains lines in the format "key=value" (no comments).
 *       - There is no whitespace before or after the '=' character.
 *       - The search is case-sensitive.
 */

INT8* dcmUtilsGetFileEntry(const INT8* fileName, const INT8* searchEntry)
{
    if(fileName == NULL || searchEntry == NULL)
    {
        return NULL;
    }
    FILE *fp = NULL;
    char* entryValue = NULL;

    fp = fopen(fileName, "r");
    if(NULL != fp)
    {
        char line[512];
        size_t entryLen = strlen(searchEntry);
        while (fgets(line, sizeof(line), fp))
        {
            if (line[entryLen] == '=' && strncmp(line, searchEntry, entryLen) == 0 )
            {
                char *value = line + entryLen + 1;
                char *checkNewline = strpbrk(value, "\r\n"); // just a saftey check
                if (checkNewline)
                {
                    *checkNewline = '\0';
                }
                entryValue = strdup(value);
                break;
            }
        }
        fclose(fp);
    }
    return entryValue;
}
