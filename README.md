# 三块钱 DAPLink

用沁恒 **CH32X035F7P6** 做一支能给 ARM 微控制器下载、调试的 USB 探针。小板通过 Type‑C 接电脑，提供 **CMSIS‑DAP v2（SWD）** 和 **USB CDC 虚拟串口**。已用自制探针完成 STM32F103C8T6 的实板烧录测试，并在 PC13 上跑过闪灯程序。

![三块钱 DAPLink 实物照。左侧为 USB Type-C，中间是 CH32X035F7P6 和四针烧录口，右侧是目标 SWD 排针。](docs/images/3cny-ch32x035-daplink.jpg)

## 为什么选 CH32X035

- **便宜。** 从「三块钱」的成本目标出发，让一颗 MCU 同时承担 USB 通信、SWD 调试和串口桥接。实际成本随元件价格、PCB 拼板和采购数量而变。
- **看好 RISC‑V 的未来。** 把青稞 RISC‑V MCU 用在每天都可能用到的嵌入式工具上，既能熟悉 RISC‑V 工具链，也能继续服务常用的 ARM 目标板。
- **原生 USB。** 芯片内置 USB 2.0 Full‑Speed 控制器和 PHY，速率为 **12 Mbps**。一条 Type‑C 数据线就能同时承载调试和串口通信，板上省去外置 USB 桥接芯片。[沁恒 CH32X035 产品资料](https://www.wch.cn/products/CH32X035.html)
- **资源够用。** 青稞 V4C 内核最高 48 MHz，F7P6 提供 62 KB Flash 与 20 KB SRAM。本次实板验证的探针固件为 21,672 字节。[沁恒 CH32X035 产品资料](https://www.wch.cn/products/CH32X035.html)

## 功能

| 功能 | 实现 |
| --- | --- |
| USB 调试 | CMSIS‑DAP v2，USB Bulk 传输，Windows 使用 WinUSB |
| 目标端 | ARM SWD，支持 SWCLK、SWDIO 和目标 NRST |
| USB 串口 | CDC ACM 连接 USART2，3.3 V TTL，默认 115200、8N1 |
| 活动灯 | LED1 上电约 20 Hz 快闪约 300 ms。下游 SWD 读写期间快闪，末次活动后延续约 250 ms |
| 探针固件烧录 | WCH‑LinkE，以 RISC‑V SDI 模式连接板上四针 CHLINK |

## 嘉立创 EDA 硬件源文件

[下载原理图和 PCB 工程（.epro2）](hardware/3cny-ch32x035-daplink.epro2)。这份工程对应上图实物与本仓库的固件引脚定义。

下载后，在嘉立创 EDA 专业版选择 **文件 → 导入 → 嘉立创 EDA（专业版）**，选中 `.epro2` 工程即可查看和编辑原理图及 PCB。[嘉立创 EDA 专业版导入指南](https://prodocs.lceda.cn/cn/import-export/import-lceda-pro/)

## 接线

### 给 ARM 目标板下载和调试

探针用 USB 数据线接电脑，右侧目标排针按丝印接线。

| 探针丝印 | 接到目标板 | 探针 MCU 引脚 |
| --- | --- | --- |
| `3V3` | 目标需要由探针供电时接目标 `3V3` | 板上 3.3 V 电源 |
| `CLK` | `SWCLK` | PA1，第 7 脚 |
| `DIO` | `SWDIO` | PA0，第 6 脚 |
| `NRST` | `NRST`，可选 | PC1，第 5 脚，拉低复位，释放时为弱上拉输入 |
| `GND` | `GND` | 公共地 |

SWD 使用 **3.3 V 电平**。目标板自供电时接信号和 GND，目标板由探针供电时只使用一路电源。

### 给探针本身刷固件

板上 `V C D G` 四针是 CHLINK。WCH‑LinkE 使用 **RISC‑V 模式**，对应关系如下。

| CHLINK 丝印 | WCH‑LinkE | CH32X035F7P6 |
| --- | --- | --- |
| `V` | 3.3 V | VDD |
| `C` | CLK | PC19，第 20 脚 |
| `D` | DIO | PC18，第 19 脚 |
| `G` | GND | GND |

由 LinkE 给探针供电时，先断开探针的 Type‑C。写入并校验后，拔下 LinkE 四针，再通过 Type‑C 接回电脑。LED1 接在 PB1（第 14 脚），低电平点亮，上电快闪从新固件开始运行时触发。

### 串口

探针的 `TX`（PA2）接目标 `RX`，探针的 `RX`（PA3）接目标 `TX`，同时共地。接口使用 3.3 V TTL 电平。固件接收主机的波特率和线路格式设置，支持的波特率范围为 1200–1000000 baud。

## 从源码构建

需要 Python 3、Git，以及支持 `rv32imac_zicsr_zifencei` 的 RISC‑V 裸机 GCC 工具链。`build.py` 会拉取固定版本的 WCH SDK、ARM CMSIS‑DAP 和 TinyUSB。

```powershell
git clone https://github.com/jhwi0424/3CNY-CH32X035-DAPLINK.git
cd 3CNY-CH32X035-DAPLINK
python build.py --fetch --gcc riscv-none-elf-gcc
```

`--gcc` 也接受编译器可执行文件的完整路径。输出在 `build/`，包括 ELF、HEX、BIN 和链接映射文件。

- **WCH‑LinkUtility** 可加载 `build/ch32x035-daplink.hex`，HEX 中的 Flash 地址从 `0x08000000` 开始。用 LinkE 的 RISC‑V 模式写入后执行校验。[沁恒 WCH‑LinkUtility](https://www.wch.cn/downloads/WCH-LinkUtility_ZIP.html)
- **WCH 版 OpenOCD** 使用自带的 `wch-riscv.cfg`，其 BIN 烧录地址采用 `0x00000000` Flash 映射。下面的命令写入探针应用区、校验并重启。[沁恒 WCH OpenOCD](https://github.com/openwch/openocd_wch)

```powershell
openocd -f wch-riscv.cfg -c "init; halt; flash write_image erase build/ch32x035-daplink.bin 0x00000000 bin; verify_image build/ch32x035-daplink.bin 0x00000000 bin; reset run; shutdown"
```

默认 USB VID/PID `1209:0001` 是私有测试用的共享标识，在公开分发、销售或量产前需用项目获配的 VID/PID 执行 `python build.py --usb-id XXXX:YYYY`。仓库提供可构建源码。[pid.codes 测试 PID](https://pid.codes/1209/0001/)

## OpenOCD 连接示例

把 STM32F103C8T6 接到目标 SWD 排针后，可以用带 CMSIS‑DAP 后端的 OpenOCD 检测目标。此命令只识别并列出目标。

```powershell
openocd -f interface/cmsis-dap.cfg -c "cmsis-dap backend usb_bulk; transport select swd" -f target/stm32f1x.cfg -c "adapter speed 1000; init; targets; shutdown"
```

使用 Keil 或 pyOCD 时选择 CMSIS‑DAP、SWD 和实际目标芯片型号。目标 Flash 算法由调试软件按芯片选择。[ARM CMSIS‑DAP 固件说明](https://arm-software.github.io/CMSIS-DAP/latest/dap_firmware.html)

## 实板验证

| 验证项 | 结果 |
| --- | --- |
| 探针固件烧录 | 经 WCH‑LinkE 写入后，21,672 字节读回与构建文件逐字节一致 |
| Windows USB | `CMSIS-DAP v2` 自动绑定 WinUSB，CDC 枚举为 `COM14` 并可打开，端口号随电脑而变 |
| SWD 与复位 | USB 命令响应、SWD 时钟设置和探针 NRST 拉低、释放、读回通过 |
| STM32F103C8T6 | OpenOCD 在 1 MHz SWD 设置下完成临时程序写入与校验，读到 `DPIDR 0x1BA01477` |
| PC13 闪灯 | 读回 GPIO 电平交替变化。实验结束后擦回临时页，整片 64 KB Flash 与原备份逐字节一致 |
| 串口收发 | COM 端口枚举和打开已验证，外接 TX/RX 回环待测 |

## 源码入口

| 路径 | 内容 |
| --- | --- |
| [`firmware/`](firmware/) | SWD 引脚适配、USB 复合设备描述符、CDC 串口桥接与 LED 状态 |
| [`build.py`](build.py) | 固定依赖版本并交叉编译 |

协议栈和芯片外设代码来自各自的上游项目。[ARM CMSIS‑DAP](https://github.com/ARM-software/CMSIS-DAP) · [TinyUSB](https://github.com/hathach/tinyusb) · [沁恒 CH32X035 SDK](https://github.com/openwch/ch32x035)
