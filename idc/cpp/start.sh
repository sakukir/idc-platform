#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd "${SCRIPT_DIR}/../.." && pwd)
CONFIG_FILE="${PROJECT_CONFIG_FILE:-${REPO_ROOT}/conf/config.ini}"

ini_get() {
  local section="$1"
  local key="$2"
  awk -F'=' -v section="$section" -v key="$key" '
    function trim(s) { gsub(/^[ \t\r\n]+|[ \t\r\n]+$/, "", s); return s }
    /^\s*[#;]/ { next }
    /^\s*\[/ {
      current=$0
      gsub(/^\s*\[|\]\s*$/, "", current)
      current=trim(current)
      next
    }
    current==section {
      lhs=trim($1)
      if (lhs==key) {
        $1=""
        sub(/^=/, "", $0)
        print trim($0)
        exit
      }
    }
  ' "${CONFIG_FILE}"
}

PROJECT_ROOT=$(ini_get paths project_root)
DATA_ROOT=$(ini_get paths data_root)
LOG_ROOT=$(ini_get paths log_root)
ORACLE_CONNSTR=$(ini_get oracle connstr)
WALLET_PATH=$(ini_get oracle wallet_path)
FILESERVER_HOST=$(ini_get network fileserver_host)
FILESERVER_PORT=$(ini_get network fileserver_port)
FTP_HOST=$(ini_get network ftp_host)
FTP_PORT=$(ini_get network ftp_port)

PROJECT_ROOT=${PROJECT_ROOT:-${REPO_ROOT}}
DATA_ROOT=${DATA_ROOT:-${PROJECT_ROOT}/data}
LOG_ROOT=${LOG_ROOT:-${PROJECT_ROOT}/log}
FILESERVER_HOST=${FILESERVER_HOST:-127.0.0.1}
FILESERVER_PORT=${FILESERVER_PORT:-5005}
FTP_HOST=${FTP_HOST:-127.0.0.1}
FTP_PORT=${FTP_PORT:-21}

if [[ -n "${WALLET_PATH}" ]]; then
  export TNS_ADMIN="${WALLET_PATH}"
fi

TOOLS_BIN="${PROJECT_ROOT}/build/tools"
IDC_BIN="${PROJECT_ROOT}/build/idc"

if [[ ! -x "${TOOLS_BIN}/procctl" ]]; then
  TOOLS_BIN="${PROJECT_ROOT}/tools/bin"
fi

if [[ ! -x "${IDC_BIN}/crtsurfdata" ]]; then
  IDC_BIN="${PROJECT_ROOT}/idc/bin"
fi

PROCCTL="${TOOLS_BIN}/procctl"
RAW_TMP="${DATA_ROOT}/tmp/surfdata"
SURF_DATA="${DATA_ROOT}/surfdata"
FTP_STAGE="${DATA_ROOT}/tmp/ftpputest"
TCP_PUT_STAGE="${DATA_ROOT}/tmp/tcpputest"
TCP_GET_STAGE="${DATA_ROOT}/tmp/tcpgetest"
FTP_LIST_DIR="${DATA_ROOT}/ftplist"
DMIN_DATA="${DATA_ROOT}/dmindata"
DMIN_STATE="${DATA_ROOT}/dmining"
XML_VIP="${DATA_ROOT}/xmltodb/vip"
XML_VIP_BAK="${DATA_ROOT}/xmltodb/vipbak"
XML_VIP_ERR="${DATA_ROOT}/xmltodb/viperr"

mkdir -p \
  "${RAW_TMP}" "${SURF_DATA}" "${FTP_STAGE}" "${TCP_PUT_STAGE}" "${TCP_GET_STAGE}" \
  "${FTP_LIST_DIR}" "${DMIN_DATA}" "${DMIN_STATE}" "${XML_VIP}" "${XML_VIP_BAK}" "${XML_VIP_ERR}" \
  "${LOG_ROOT}"

# 此脚本用于启动数据共享平台全部的服务程序。

# 生成气象站点观测的分钟数据，程序每分钟运行一次。
"${PROCCTL}" 60 "${IDC_BIN}/crtsurfdata" "${PROJECT_ROOT}/idc/ini/stcode.ini" "${RAW_TMP}" "${LOG_ROOT}/crtsurfdata.log" csv,xml,json

# 清理原始的气象观测数据目录中的历史数据文件。
"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${RAW_TMP}" "*" 0.02

# 压缩后台服务程序的备份日志。
"${PROCCTL}" 300 "${TOOLS_BIN}/gzipfiles" "${LOG_ROOT}" "*.log.20*" 0.02

# FTP 下载链路。
"${PROCCTL}" 30 "${TOOLS_BIN}/ftpgetfiles" "${LOG_ROOT}/ftpgetfiles_surfdata.log" \
  "<host>${FTP_HOST}:${FTP_PORT}</host><mode>1</mode><username>wucz</username><password>oracle</password><localpath>${SURF_DATA}</localpath><remotepath>${RAW_TMP}</remotepath><matchname>SURF_ZH*.XML,SURF_ZH*.CSV</matchname><listfilename>${FTP_LIST_DIR}/ftpgetfiles_surfdata.list</listfilename><ptype>1</ptype><okfilename>${FTP_LIST_DIR}/ftpgetfiles_surfdata.xml</okfilename><checkmtime>true</checkmtime><timeout>80</timeout><pname>ftpgetfiles_surfdata</pname>"

"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${SURF_DATA}" "*" 0.04

# FTP 上传链路。
"${PROCCTL}" 30 "${TOOLS_BIN}/ftpputfiles" "${LOG_ROOT}/ftpputfiles_surfdata.log" \
  "<host>${FTP_HOST}:${FTP_PORT}</host><mode>1</mode><username>wucz</username><password>oracle</password><localpath>${RAW_TMP}</localpath><remotepath>${FTP_STAGE}</remotepath><matchname>SURF_ZH*.JSON</matchname><ptype>1</ptype><okfilename>${FTP_LIST_DIR}/ftpputfiles_surfdata.xml</okfilename><timeout>80</timeout><pname>ftpputfiles_surfdata</pname>"

"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${FTP_STAGE}" "*" 0.04

# TCP 文件传输链路。
"${PROCCTL}" 10 "${TOOLS_BIN}/fileserver" "${FILESERVER_PORT}" "${LOG_ROOT}/fileserver.log"

"${PROCCTL}" 20 "${TOOLS_BIN}/tcpputfiles" "${LOG_ROOT}/tcpputfiles_surfdata.log" \
  "<ip>${FILESERVER_HOST}</ip><port>${FILESERVER_PORT}</port><ptype>1</ptype><clientpath>${FTP_STAGE}</clientpath><andchild>true</andchild><matchname>*.XML,*.CSV,*.JSON</matchname><srvpath>${TCP_PUT_STAGE}</srvpath><timetvl>10</timetvl><timeout>50</timeout><pname>tcpputfiles_surfdata</pname>"

"${PROCCTL}" 20 "${TOOLS_BIN}/tcpgetfiles" "${LOG_ROOT}/tcpgetfiles_surfdata.log" \
  "<ip>${FILESERVER_HOST}</ip><port>${FILESERVER_PORT}</port><ptype>1</ptype><srvpath>${TCP_PUT_STAGE}</srvpath><andchild>true</andchild><matchname>*.XML,*.CSV,*.JSON</matchname><clientpath>${TCP_GET_STAGE}</clientpath><timetvl>10</timetvl><timeout>50</timeout><pname>tcpgetfiles_surfdata</pname>"

"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${TCP_GET_STAGE}" "*" 0.02

# Oracle 入库链路。
"${PROCCTL}" 120 "${IDC_BIN}/obtcodetodb" "${PROJECT_ROOT}/idc/ini/stcode.ini" "${ORACLE_CONNSTR}" "" "${LOG_ROOT}/obtcodetodb.log"
"${PROCCTL}" 10 "${IDC_BIN}/obtmindtodb" "${SURF_DATA}" "${ORACLE_CONNSTR}" "" "${LOG_ROOT}/obtmindtodb.log"

if command -v sqlplus >/dev/null 2>&1; then
  "${PROCCTL}" 120 sqlplus "${ORACLE_CONNSTR}" "@${PROJECT_ROOT}/idc/sql/deletetable.sql"
fi

"${PROCCTL}" 3600 "${TOOLS_BIN}/dminingoracle" "${LOG_ROOT}/dminingoracle_ZHOBTCODE.log" \
  "<connstr>${ORACLE_CONNSTR}</connstr><selectsql>select obtid,cityname,provname,lat,lon,height from T_ZHOBTCODE</selectsql><fieldstr>obtid,cityname,provname,lat,lon,height</fieldstr><fieldlen>10,30,30,10,10,10</fieldlen><bfilename>ZHOBTCODE</bfilename><efilename>toidc</efilename><outpath>${DMIN_DATA}</outpath><timeout>30</timeout><pname>dminingoracle_ZHOBTCODE</pname>"

"${PROCCTL}" 30 "${TOOLS_BIN}/dminingoracle" "${LOG_ROOT}/dminingoracle_ZHOBTMIND.log" \
  "<connstr>${ORACLE_CONNSTR}</connstr><selectsql>select obtid,to_char(ddatetime,'yyyymmddhh24miss'),t,p,u,wd,wf,r,vis,keyid from T_ZHOBTMIND where keyid>:1 and obtid like '5%%'</selectsql><fieldstr>obtid,ddatetime,t,p,u,wd,wf,r,vis,keyid</fieldstr><fieldlen>5,19,8,8,8,8,8,8,8,15</fieldlen><bfilename>ZHOBTMIND</bfilename><efilename>togxpt</efilename><outpath>${DMIN_DATA}</outpath><starttime></starttime><incfield>keyid</incfield><incfilename>${DMIN_STATE}/dminingoracle_ZHOBTMIND_togxpt.keyid</incfilename><timeout>30</timeout><pname>dminingoracle_ZHOBTMIND_togxpt</pname><maxcount>1000</maxcount><connstr1>${ORACLE_CONNSTR}</connstr1>"

"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${DMIN_DATA}" "*" 0.02

"${PROCCTL}" 20 "${TOOLS_BIN}/tcpputfiles" "${LOG_ROOT}/tcpputfiles_togxpt.log" \
  "<ip>${FILESERVER_HOST}</ip><port>${FILESERVER_PORT}</port><ptype>1</ptype><clientpath>${DMIN_DATA}</clientpath><srvpath>${XML_VIP}</srvpath><andchild>true</andchild><matchname>*.XML</matchname><timetvl>10</timetvl><timeout>50</timeout><pname>tcpputfiles_togxpt</pname>"

"${PROCCTL}" 10 "${TOOLS_BIN}/xmltodb" "${LOG_ROOT}/xmltodb_vip.log" \
  "<connstr>${ORACLE_CONNSTR}</connstr><inifilename>${PROJECT_ROOT}/idc/ini/xmltodb.xml</inifilename><xmlpath>${XML_VIP}</xmlpath><xmlpathbak>${XML_VIP_BAK}</xmlpathbak><xmlpatherr>${XML_VIP_ERR}</xmlpatherr><timetvl>5</timetvl><timeout>50</timeout><pname>xmltodb_vip</pname>"

"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${XML_VIP_BAK}" "*" 0.02
"${PROCCTL}" 300 "${TOOLS_BIN}/deletefiles" "${XML_VIP_ERR}" "*" 0.02

"${PROCCTL}" 3600 "${TOOLS_BIN}/deletetable" "${LOG_ROOT}/deletetable_ZHOBTMIND.log" \
  "<connstr>${ORACLE_CONNSTR}</connstr><tname>T_ZHOBTMIND</tname><keycol>rowid</keycol><where>where ddatetime<sysdate-1</where><maxcount>100</maxcount><timeout>120</timeout><pname>deletetable_ZHOBTMIND</pname>"

"${PROCCTL}" 3600 "${TOOLS_BIN}/migratetable" "${LOG_ROOT}/migratetable_ZHOBTMIND1.log" \
  "<connstr>${ORACLE_CONNSTR}</connstr><tname>T_ZHOBTMIND1</tname><totname>T_ZHOBTMIND1_HIS</totname><keycol>rowid</keycol><where>where ddatetime<sysdate-0.5</where><maxcount>100</maxcount><timeout>120</timeout><pname>migratetable_ZHOBTMIND1</pname>"

"${PROCCTL}" 3600 "${TOOLS_BIN}/deletetable" "${LOG_ROOT}/deletetable_ZHOBTMIND1_HIS.log" \
  "<connstr>${ORACLE_CONNSTR}</connstr><tname>T_ZHOBTMIND1_HIS</tname><keycol>rowid</keycol><where>where ddatetime<sysdate-1</where><maxcount>100</maxcount><timeout>120</timeout><pname>deletetable_ZHOBTMIND1_HIS</pname>"
