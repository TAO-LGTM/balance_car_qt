# 平衡车调试上位机（BalanceCarMonitor）

配套自平衡车的 Qt 调试工具：串口接收小车每 20ms 上报的 6 通道 CSV 遥测，用 QCustomPlot 实时绘制 6 路波形，支持 CSV 录制。
在开源项目 [gropery/Qt_QSerialPort_QCustomPlot](https://github.com/gropery/Qt_QSerialPort_QCustomPlot)（Qt5 串口助手 + QCustomPlot 波形窗口示例）基础上二次开发。

![preview](docs/preview.png)

## 功能

- **串口通信**：QSerialPort 枚举端口，波特率/数据位/停止位/校验位可配（遥测默认 921600，8-N-1），打开/关闭与错误提示
- **分包处理**：`QByteArray` 行缓冲按 `\n` 切行，处理半包/粘包，去 `\r`、跳过空行；残留缓冲 4KB 上限清空
- **协议解析**：`split(',')` 必须恰好 6 列，逐列 `toDouble` + `qIsFinite` 校验；失败行计入 FErr，有效帧计入 FNum，顶部显示收发字节速率与帧率
- **QCustomPlot 实时波形**：6 条固定命名曲线
  `实际角度θ(°) / 目标角度θ_ref(°) / 角速度θ_dot(rad/s) / 左轮速ω_L(rad/s) / 右轮速ω_R(rad/s) / 目标轮速ω_ref(rad/s)`
  - 数据写入（`addData`）与界面刷新（20ms 定时 `replot(rpQueuedReplot)`）分离
  - X 轴自动跟随滚动（默认 1000 帧窗口，20ms/帧 = 20s），可从 0 帧开始显示
  - Y 轴自适应（浮点 ±10% 余量）
  - 曲线显隐/加粗/颜色/线型、滚轮缩放、拖拽、波形截图 PNG
- **CSV 录制**：工具栏「保存数据」开关，打开串口时按行写入 `t_s` + 6 列，带表头，`t_s` 按 20ms/帧推算
- **仿真数据源**：无需接板子，「仿真」页勾选启动发送即定时生成 6 列正弦 CSV，走与串口完全相同的解析流水线
- **固件升级（串口 IAP）**：工具栏「固件升级」选 `.bin` → 发 `ota` 请求进 Bootloader → 收 `BOOT_READY` 发 `OTA_START <size> <crc32>` → 收 `OTA_READY` 发固件字节 → 显示 `OTA_OK` / `OTA_ERR`。OTA 状态机接管升级期间的文本行，CRC32 与 Bootloader 一致，三步超时定时器；协议见 `balance_car/bootloader/bootloader_main.c`
- **命令行自测**：`BCM_SIM=1 ./BalanceCarMonitor.exe` 自动喂 2.5s 仿真帧、把主窗口和波形窗口截图保存为 `bcm_sim_*.png` 后退出

## 遥测协议（来自 `balance_car` 固件 USART2，921600，每 20ms 一帧）

```
theta_deg,theta_ref_deg,theta_dot_rad_s,omega_l_rad_s,omega_r_rad_s,omega_ref_rad_s\n
示例：1.23,0.50,0.456,12.345,12.101,12.000
```

## 编译运行

Qt 5.14.2 + MinGW（Qt 5.14 + Qt Creator 打开 `BalanceCarMonitor.pro` 即可）：

```bash
qmake BalanceCarMonitor.pro
mingw32-make -j4
```

## 目录

```
mainwindow.*        主窗口：串口配置/收发显示、按行分包与 6 列 CSV 解析、CSV 录制、仿真数据源
plot.*              波形窗口：QCustomPlot 初始化、6 通道数据写入、定时刷新、坐标轴/曲线设置
qcustomplot.*       QCustomPlot 2.1.0 源码（GPL-3.0，未修改）
openserialport.*    串口下拉框（点击扫描可用串口）
images/, res.qrc    界面资源（来自原开源工程）
docs/preview.png    界面截图
```

## 相对原开源工程的改动

- 删除原 0x3A/0x3B 二进制协议状态机，改为按行 + CSV 6 列解析（`processRecvData` / `handleLine`）
- `Plot::onNewDataArrived` 改为接收 `QVector<double>`，6 条曲线固定命名
- 波形窗口打开即自动刷新；Y 轴自适应改为浮点 ±10% 余量（原实现 int 截断对 ±5° 范围失效）
- X 轴跟随滚动从第 0 帧开始显示；波形截图文件名带时间戳
- CSV 录制增加表头与 `t_s` 列；仿真改为走同一解析流水线的 CSV 数据
- 修复 `plot.ui` 中原 promoted widget 的 include 路径（`qcustomplot/qcustomplot.h` → `qcustomplot.h`）
- 新增「固件升级」（串口 IAP）功能：工具栏动作 + OTA 状态机 + CRC32 + 超时定时器（`mainwindow.cpp` 的 `startOtaUpgrade` / `handleOtaLine` / `otaCrc32` / `otaFinish`）

## 许可

本项目包含 QCustomPlot（GPL-3.0），整体以 GPL-3.0 发布，见 [LICENSE](LICENSE)。
