# C++ 共享平台 / IDC 数据链路示例

## 项目简介

这是一个以 Linux + C++ 为基础的工程仓库，主要包含三类内容：

1. `public/` 下的公共基础库，封装了字符串、时间、目录、文件、日志、TCP 通讯、进程心跳以及 Oracle OCI 操作等通用能力。
2. `tools/cpp/` 下的通用工具程序，覆盖进程托管、文件传输、FTP 同步、XML 入库、Oracle 数据抽取、表清理/迁移等功能。
3. `idc/cpp/` 下的 IDC 数据处理程序，以气象观测数据为例，串联了数据生成、传输、入库、抽取和维护流程。

从当前代码看，这不是单一业务系统，而是一套偏内部工程化的“数据采集 + 文件分发 + Oracle 入库/出库 + 定时维护”示例体系。

## 核心功能

- 生成气象站点分钟级观测数据，输出为 `csv`、`xml`、`json` 等文件。
- 通过 FTP 或 TCP 协议在目录之间同步文件。
- 将 XML 文件按配置映射入库到 Oracle 表，支持成功备份、失败归档。
- 从 Oracle 表中抽取数据生成 XML 文件，用于后续分发或再次入库。
- 对 Oracle 中的历史数据执行清理、迁移和定期维护。
- 通过 `procctl` 托管常驻进程，并结合共享心跳做进程存活检测。

## 项目结构

```text
public/
  _public.h/_public.cpp        公共基础库
  db/oracle/_ooci.h/_ooci.cpp  Oracle OCI 封装
  ftplib.c/h                   FTP 库
  demo/                        基础能力示例

tools/cpp/
  procctl.cpp                  进程托管/守护工具
  checkproc.cpp                进程检查工具
  deletefiles.cpp              目录清理
  gzipfiles.cpp                日志压缩
  ftpgetfiles.cpp              FTP 下载
  ftpputfiles.cpp              FTP 上传
  tcpputfiles.cpp              TCP 上传
  tcpgetfiles.cpp              TCP 下载
  fileserver.cpp               TCP 文件服务端
  xmltodb.cpp                  XML 入库 Oracle
  dminingoracle.cpp            Oracle 抽取生成 XML
  deletetable.cpp              Oracle 表清理
  migratetable.cpp             Oracle 表迁移
  syncref.cpp / syncinc.cpp    Oracle 数据同步

idc/cpp/
  crtsurfdata.cpp              气象站点观测数据生成
  obtcodetodb.cpp              站点基础数据入库
  obtmindtodb.cpp              气象分钟数据入库
  idcapp.cpp/.h                气象数据入库公共逻辑
  start.sh                     启动脚本
  stop.sh                      停止脚本

idc/ini/
  stcode.ini                   气象站点配置
  xmltodb.xml                  XML 文件入库映射配置

idc/sql/
  createtable.sql              建表脚本
  deletetable.sql              清理脚本
```

## 技术栈 / 依赖

- 操作系统：Linux
- 编译器：g++
- 构建工具：make
- 数据库：Oracle，使用 OCI 接口，依赖 `ORACLE_HOME` 和 `-lclntsh`
- 文件传输：仓库内置 FTP 实现 `ftplib.c` / `ftplib.h`
- 网络通信：原生 TCP socket
- 并发/调度：`fork` 子进程模型 + `procctl` 周期托管

说明：

- 代码里的 makefile 和启动脚本使用了大量绝对路径，例如 `/project/public`、`/project/tools/bin`、`/project/idc/bin`。
- 如果仓库实际路径不是 `/project`，需要同步调整 makefile 和脚本中的路径。
- Oracle 相关依赖是否完整可用，取决于本机是否已正确安装客户端并配置 `ORACLE_HOME`、`tnsnames.ora` 等环境。

## 构建与运行

### 构建

各目录独立构建：

```bash
make -C public
make -C tools/cpp
make -C idc/cpp
```

如果需要编译示例程序，再分别进入对应 `demo/` 目录执行 `make`。

也可以使用新的 CMake 构建体系：

```bash
cmake -S . -B build
cmake --build build -j4
```

构建产物输出到：

- `build/public/`
- `build/tools/`
- `build/idc/`

### 运行

当前代码以“一个进程一个职责”的方式运行，常见启动形式是：

```bash
/project/tools/bin/procctl <间隔秒数> <程序路径> <程序参数...>
```

例如 `idc/cpp/start.sh` 中会由 `procctl` 托管多个常驻任务：

- `crtsurfdata` 周期生成观测数据文件
- `ftpgetfiles` / `ftpputfiles` 做 FTP 同步
- `fileserver` 提供 TCP 文件服务
- `tcpputfiles` / `tcpgetfiles` 做 TCP 文件同步
- `obtcodetodb` / `obtmindtodb` 将数据写入 Oracle
- `dminingoracle` 从 Oracle 抽取数据生成 XML
- `xmltodb` 将 XML 再入库
- `deletetable` / `migratetable` 做历史数据维护

停止脚本为 `idc/cpp/stop.sh`，会先尝试正常退出，再强制结束残留进程。

补充：

- 新版 `idc/cpp/start.sh` 会优先读取 `conf/config.ini`
- 如果 `build/tools/procctl` 和 `build/idc/*` 存在，启动脚本会优先使用 `build/` 下的 CMake 产物
- 如果 `build/` 下没有对应程序，脚本会回退到原有 `tools/bin/`、`idc/bin/`

## 配置说明

### `conf/config.ini` / `conf/config.ini.example`

仓库采用“模板入库、真实配置本地保存”的方式管理敏感配置：

- `conf/config.ini.example`：可提交到 Git 的配置模板
- `conf/config.ini`：本地实际使用的配置文件，已加入 `.gitignore`，不会提交

初始化方式：

```bash
cp conf/config.ini.example conf/config.ini
```

然后按实际环境修改以下字段：

- `[oracle].connstr`：Oracle 连接串
- `[oracle].wallet_path`：Oracle Wallet 目录
- `[network]`：文件服务和 FTP 地址/端口
- `[paths]`：项目根目录、数据目录、日志目录

说明：

- 如果使用 Oracle Wallet，请确保 `wallet_path` 指向实际钱包目录
- 运行程序前需要设置 `TNS_ADMIN` 指向钱包目录，新的启动脚本会根据 `config.ini` 自动处理
- `conf/wallet/` 目录也已加入 `.gitignore`，钱包文件只保留在本地环境

### `idc/ini/stcode.ini`

站点基础配置文件，内容是按“省份、站号、站名、纬度、经度、海拔”组织的站点清单。`crtsurfdata` 会读取它来生成各站点的观测数据。

### `idc/ini/xmltodb.xml`

XML 文件到 Oracle 表的映射配置。当前文件中可以确认的规则是：

- `ZHOBTCODE_*.XML` 入库到 `T_ZHOBTCODE1`
- `ZHOBTMIND_*.XML` 入库到 `T_ZHOBTMIND1`

其中：

- `uptbz=1` 表示遇到重复记录时允许更新
- `execsql` 表示入库前先执行一次 SQL

### 运行参数

仓库中的程序普遍采用 `logfilename + xmlbuffer` 作为运行参数，`xmlbuffer` 是一段内联 XML 配置。例如：

```xml
<connstr>idc/idcpwd@snorcl11g_128</connstr>
<charset>Simplified Chinese_China.AL32UTF8</charset>
<xmlpath>/idcdata/xmltodb/vip</xmlpath>
<xmlpathbak>/idcdata/xmltodb/vipbak</xmlpathbak>
<xmlpatherr>/idcdata/xmltodb/viperr</xmlpatherr>
```

常见字段含义如下：

- `connstr`：Oracle 连接串
- `charset`：客户端字符集
- `timeout`：进程心跳超时时间
- `pname`：进程名
- `timetvl`：扫描/轮询间隔
- `clientpath` / `srvpath` / `localpath`：本地或服务端目录
- `matchname`：文件名匹配规则
- `ptype`：文件处理方式，例如删除或备份

### Oracle 连通性测试

仓库新增了一个正式的 Oracle 连通性测试工具：

```bash
build/tools/oracleping conf/config.ini
```

作用：

- 读取 `conf/config.ini` 中的 `connstr` 和 `wallet_path`
- 自动设置 `TNS_ADMIN`
- 执行 `select sysdate from dual`

如果输出类似以下内容，说明连接正常：

```text
connected: 2026-04-13 09:35:56
```

## 模块设计 / 架构说明

### 1. 公共基础库

`public/_public.*` 提供仓库内复用度最高的基础能力，包括：

- 字符串处理：裁剪、替换、大小写转换、数字提取、模式匹配
- 时间处理：字符串时间和 `time_t` 的互转、时间偏移
- 文本解析：按分隔符拆分、按 XML 标签读取字段
- 文件和目录：读写文件、目录遍历、改名、时间戳设置
- 日志：统一文件日志输出
- TCP：`ctcpclient` / `ctcpserver`
- 心跳：`cpactive`

### 2. Oracle 封装

`public/db/oracle/_ooci.*` 封装了 Oracle OCI 操作，提供：

- `connection`：数据库连接、提交、回滚、断开
- `sqlstatement`：SQL prepare / bind / execute / next

代码里的数据入库与抽取程序都基于这个封装，而不是直接散落 OCI 调用。

### 3. 文件传输链路

`fileserver.cpp`、`tcpputfiles.cpp`、`tcpgetfiles.cpp` 共同构成 TCP 文件传输链路：

- `fileserver` 作为服务端，监听端口，接受上传或下载请求
- `tcpputfiles` 作为上传端，扫描本地目录并发送文件
- `tcpgetfiles` 作为下载端，从服务端目录拉取文件

从代码看，`fileserver` 采用 `accept + fork` 的方式处理连接，父进程继续接受新连接，子进程负责具体文件收发。

### 4. FTP 同步链路

`ftpgetfiles.cpp` 和 `ftpputfiles.cpp` 提供基于 FTP 的增量同步能力：

- 通过文件名匹配规则筛选目标文件
- 通过 `okfilename` 记录已处理文件
- 可选按文件时间判断是否需要重新下载
- 支持下载后删除或备份源文件

### 5. XML 入库链路

`xmltodb.cpp` 负责把 XML 文件批量导入 Oracle：

- 按 `xmltodb.xml` 匹配文件与表名
- 读取目标表字段和主键
- 生成 insert / update SQL
- 成功文件移动到备份目录，失败文件移动到错误目录

### 6. IDC 数据示例链路

`idc/cpp/` 以气象观测数据为例，体现一条完整的数据链路：

- `crtsurfdata` 根据站点配置生成原始观测文件
- `obtcodetodb` 将站点基础数据写入 Oracle
- `obtmindtodb` 将分钟观测数据写入 Oracle
- `dminingoracle` 从 Oracle 抽取数据生成 XML
- `xmltodb` 再将 XML 批量回灌到目标表

`idcapp.cpp/.h` 里封装了观测数据的一条记录解析和入库逻辑，包含 XML/CSV 两种解析方式，以及温度、气压、风速等字段的单位转换。

## 日志 / 监控 / 异常处理

- 所有主要程序都写入独立日志文件，日志对象统一使用 `clogfile`。
- 进程通过 `cpactive` 写入心跳信息，配合 `procctl` 做守护和超时检测。
- 大部分长驻程序对 `SIGINT`、`SIGTERM` 做了退出处理。
- `xmltodb` 会把成功文件移动到备份目录，把失败文件移动到错误目录，便于人工排查。
- `ftpgetfiles` 会维护已处理文件清单，避免重复下载。
- `fileserver` 和 TCP 客户端/服务端程序都在连接失败、读写失败时立即记录日志并退出或中止本轮任务。

根据当前代码，尚不能完全确认仓库是否已经接入统一指标系统、告警系统或外部监控平台。

## 适用场景

- 内部数据中心的数据采集和分发
- Oracle ETL / 轻量级文件入库任务
- 站点、气象、物联网类分钟级数据处理
- 基于文件目录的异步传输和落库流水线
- 需要常驻进程、周期扫描、心跳监控的后台服务

## 后续可优化方向

- 将 `/project` 这类绝对路径改为可配置项，提升可移植性
- 为运行参数补充统一 schema 或配置模板，降低启动脚本维护成本
- 补充各程序的输入输出示例、错误码说明和最小可运行环境
- 为文件传输协议、XML 映射规则、Oracle 表结构增加更完整的文档
- 增加单元测试或最小集成测试，覆盖 XML 解析、路径替换、目录扫描、入库冲突处理等关键逻辑
- 补充指标和告警能力，至少覆盖进程心跳、入库失败率、积压文件数

## 信息缺口

以下信息根据当前代码暂无法完全确认，补充后可以把 README 写得更完整：

- 项目的正式名称、归属团队和最终业务场景
- `procctl` 的完整行为说明，例如重启策略、超时判定、心跳存储位置
- Oracle 侧的完整表结构、主键、序列和索引设计
- `fileserver` 与客户端之间的完整协议格式和错误码约定
- 各目录的生产部署方式、权限要求和宿主机拓扑
- 是否存在配置中心、注册发现、统一日志采集或外部监控接入
- `tools/cpp/demo`、`public/demo` 中示例程序是否属于生产链路还是纯教学代码
- `webserver`、`inetd`、`rinetd` 等程序在当前工程中的实际使用范围
