# 基于 FreeRTOS 的智能手表设计说明

## 1. 项目目标

将 STM32F401RE 智能手表裸机参考工程改造成 FreeRTOS 多任务工程，保留并完善
GC9A01 圆形 LCD、LVGL、CST816D 触控和 RTC 功能，新增闲置自动息屏与时间校准。

项目以评分表中的基础 100 分项目为目标，不实现可选 I2S 闹钟提示音。

项目源码以 GitCode 仓库 `https://gitcode.com/m0_66776583/neckedf401re` 的最新
`main` 分支为主基线。实施开始时记录具体上游提交号，保证项目可以复现。
桌面参考工程不作为代码基线，仅用于核对接线、构建方式和硬件联调经验。

## 2. 硬件与软件环境

- MCU：STM32F401RE
- 显示屏：GC9A01，240x240，SPI1
- 触控屏：CST816D，I2C1
- 背光控制：PB8
- 实时时钟：STM32 内部 RTC，LSI 时钟源
- 调试串口：USART2
- 网络串口：USART6，可保留 ESP8266 接口但不纳入本次核心功能
- GUI：LVGL 8.3.11
- 操作系统：FreeRTOS，直接使用原生 FreeRTOS API
- 构建方式：GNU Arm Embedded Toolchain + Makefile

## 3. 系统架构

### 3.1 任务划分

| 任务 | 优先级 | 周期/触发方式 | 单一职责 |
|---|---:|---|---|
| `GuiTask` | 4，最高 | 20 ms 周期及任务通知 | 初始化 LVGL、刷新界面、处理页面和控件事件 |
| `TouchTask` | 2 | 20 ms 周期 | 采集触控、软件消抖、识别活动并通知其他任务 |
| `RtcTask` | 2 | 1 s 周期及校准队列 | 读取 RTC、向 GUI 发布时间、处理时间校准 |
| `SystemTask` | 2 | 事件驱动 | 管理背光、屏幕唤醒、系统状态 |
| `HardwareLogTask` | 1，最低 | 日志队列驱动 | 统一执行 USART2 硬件日志输出 |

FreeRTOS 空闲任务保持系统默认最低优先级。GUI 任务优先级最高，RTC 与系统管理任务
同级，日志任务最低，符合评分表要求。

### 3.2 任务通信

- `EventGroup`：
  - `WATCH_EVENT_TOUCH_ACTIVE`：检测到有效触摸。
  - `WATCH_EVENT_SCREEN_ON`：屏幕背光已开启。
  - `WATCH_EVENT_TIME_UPDATED`：RTC 时间已更新。
- `Task Notification`：
  - `TouchTask` 通知 `GuiTask` 尽快处理触控与 LVGL 输入。
- `Queue`：
  - `rtcTimeQueue`：`RtcTask` 向 `GuiTask` 发送最新年月日时分秒，长度为 1，
    使用覆盖写入，避免 GUI 使用全局变量读取 RTC 数据。
  - `rtcSetQueue`：设置页向 `RtcTask` 发送待校准时间。
  - `logQueue`：各任务向 `HardwareLogTask` 发送短日志消息。
- `Mutex`：
  - `lcdMutex`：保护 LCD/SPI 显示资源，避免并发刷新导致花屏。
  - `logMutex`：保护串口输出，避免日志交叉。
- `Software Timer`：
  - `screenOffTimer`：单次定时器。有效触控时复位，超时后通知 `SystemTask`
    关闭 PB8 背光。

LVGL 对象只允许 `GuiTask` 创建和修改。其他任务只能通过队列、事件组或任务通知
请求界面更新，从根本上避免 LVGL 并发访问。

## 4. 功能设计

### 4.1 主表盘动态走时

`RtcTask` 每秒调用 RTC 驱动读取完整日期和时间，并覆盖写入 `rtcTimeQueue`。
`GuiTask` 接收时间后更新主表盘，显示年、月、日、时、分、秒。

RTC 初始化不得在每次启动时覆盖当前时间。仅首次启动或收到校准请求时写入 RTC。

### 4.2 触控与页面切换

`TouchTask` 每 20 ms 读取一次 CST816D。连续两次检测到有效按下后才确认触摸；
释放状态同样经过确认，避免抖动和重复误触。

有效触控会：

1. 设置触控活动事件。
2. 通知 `GuiTask` 处理输入。
3. 复位自动息屏软件定时器。
4. 若屏幕已关闭，则先唤醒背光，本次触控只用于唤醒，避免误操作。

页面采用 LVGL 手势实现左右双向切换：

- 主表盘页
- 系统信息页
- 时间设置页

### 4.3 闲置自动息屏

系统启动后创建单次软件定时器，默认超时时间为 30 秒。
定时器超时回调不得直接操作复杂硬件，只通知 `SystemTask`。
`SystemTask` 收到通知后拉低 PB8，关闭背光并清除屏幕开启事件。

有效触摸会拉高 PB8、设置屏幕开启事件并重新启动软件定时器。

### 4.4 时间校准

时间设置页提供年、月、日、时、分、秒控件与“保存”按钮。
保存时由 `GuiTask` 校验日期和时间范围，然后写入 `rtcSetQueue`。
`RtcTask` 负责调用 HAL RTC 接口完成校准，成功后立即发布新时间。

日期校验至少覆盖：

- 月份范围 1 至 12。
- 小时 0 至 23，分钟和秒 0 至 59。
- 不同月份天数。
- 闰年 2 月 29 日。

### 4.5 日志

各任务通过 `logQueue` 提交固定长度日志，`HardwareLogTask` 统一经 USART2 输出。
日志用于现场展示任务启动、触控事件、息屏/唤醒、RTC 校准和错误状态。

## 5. 延时与驱动规范

- 所有任务循环使用 `vTaskDelayUntil()` 或阻塞式 FreeRTOS API。
- 运行阶段禁止使用 `HAL_Delay()`。
- LCD 和触控芯片初始化所需的硬件复位延时封装为 `Watch_DelayMs()`：
  - 调度器运行前使用 HAL 时基等待。
  - 调度器运行后使用 `vTaskDelay()`。
- HAL 时基继续使用 TIM1，SysTick 专用于 FreeRTOS。
- LCD/SPI 访问必须持有 `lcdMutex`。
- 中断服务函数不得直接调用 LVGL 或阻塞式 HAL 接口。

## 6. 文件结构

### 6.1 上游协同策略

- 当前确认的 GitCode 上游 `main` 提交为 `2ed6e0932afffe9cbeeefb6088a0ec76eda1b431`。
- 当前工作区直接克隆 GitCode 最新 `main`，保留 `origin` 指向 GitCode。
- FreeRTOS 改造在独立开发分支上完成，不直接修改桌面参考工程。
- 上游仓库内已有的 Keil 工程可以保留，但 GNU Makefile 作为主要自动验证入口。
- 上游仓库中的 `.o`、`.d`、`.hex`、`.map`、`.axf` 等构建产物不作为功能源码，
  后续通过 `.gitignore` 隔离，避免继续污染提交。
- 桌面工程中的修改必须逐项与 GitCode 最新源码比较。只有满足评分要求且通过
  编译验证的修正才手工移植，不整体覆盖上游文件。

### 6.2 计划文件

计划新增：

- `Core/Inc/watch_app.h`、`Core/Src/watch_app.c`：RTOS 对象创建、任务入口和系统编排。
- `Core/Inc/watch_ui.h`、`Core/Src/watch_ui.c`：LVGL 页面创建与更新。
- `Core/Inc/watch_types.h`：任务间共享的数据结构和事件位定义。
- `Core/Inc/watch_time.h`、`Core/Src/watch_time.c`：时间校验与 RTC 读写封装。
- `Core/Inc/watch_delay.h`、`Core/Src/watch_delay.c`：标准化硬件延时。
- `Core/Inc/FreeRTOSConfig.h`：FreeRTOS 配置。
- `Middlewares/Third_Party/FreeRTOS/`：FreeRTOS 内核源码及 Cortex-M4F 端口。
- `tests/`：可在主机运行的时间校验与状态逻辑单元测试。
- `docs/`：WBS、甘特图、架构框图、演示和答辩说明。

计划修改：

- `Core/Src/main.c`：完成硬件初始化后创建 RTOS 对象并启动调度器。
- `Core/Src/stm32f4xx_it.c`：接入 FreeRTOS 异常处理函数。
- `Core/Src/lcd_gc9a01.c`、`Core/Src/cst816d.c`：替换运行期 `HAL_Delay()`。
- `Core/Src/rtc_time.c`：支持完整日期读取和时间校准。
- `Makefile`：加入 FreeRTOS、新业务模块和主机测试目标。

## 7. 错误处理

- FreeRTOS 对象或任务创建失败：串口输出错误并进入明确的错误状态。
- 栈溢出：启用 `vApplicationStackOverflowHook()`，关闭背光并记录任务名称。
- 内存分配失败：启用 `vApplicationMallocFailedHook()`。
- RTC 读取或写入失败：保留上一次有效显示值，并记录错误日志。
- 触控读取失败：不中断 GUI 和 RTC 任务，下一周期自动重试。
- LCD 初始化失败或 SPI 超时：进入错误处理，避免继续并发刷新。

## 8. 测试与验收

### 8.1 自动验证

- 主机单元测试验证日期合法性、闰年和息屏状态逻辑。
- `make` 完整编译，要求无错误。
- 静态搜索确认任务循环中没有直接使用 `HAL_Delay()`。
- 静态搜索确认 LVGL API 只在 GUI 模块和 LVGL 端口中调用。

### 8.2 实物验收

1. 上电后屏幕正常显示主表盘，无花屏和闪烁。
2. 时间每秒更新，年月日时分秒正确走时。
3. 左右滑动可双向切换三个页面，无重复误触发。
4. 闲置 30 秒自动关闭背光。
5. 息屏后首次触控只唤醒屏幕，后续触控正常操作。
6. 设置页修改时间并保存，主表盘立即同步。
7. 串口可观察五个任务启动及关键事件日志。

## 9. 评分项映射

| 评分项 | 设计对应内容 |
|---|---|
| 任务模块化划分 15 分 | 五个单一职责任务 |
| 任务优先级设置 10 分 | GUI 最高，RTC=系统，日志最低 |
| 任务同步与资源保护 10 分 | 事件组、任务通知、队列、LCD 互斥量 |
| 延时函数标准化 5 分 | `vTaskDelay`/`vTaskDelayUntil` 与统一延时封装 |
| SPI-LCD + LVGL 12 分 | 单 GUI 任务和 LCD 互斥保护 |
| RTC 驱动 10 分 | 完整日期时间读取、每秒发布、校准写入 |
| 触控驱动 8 分 | 周期采集、按下/释放消抖、唤醒隔离 |
| 主表盘动态走时 7 分 | GUI 接收 RTC 队列并实时刷新 |
| 触控切换页面 6 分 | 三页面左右双向切换 |
| 闲置自动息屏 4 分 | FreeRTOS 单次软件定时器与系统任务 |
| 时间校准 3 分 | 设置页、校验、RTC 队列写入、同步刷新 |
| 项目文档 10 分 | WBS、甘特图、架构通信图、中文注释和接口说明 |

## 10. 范围限制

- 不实现可选 I2S 闹钟提示音。
- 不将 ESP8266 网络功能纳入核心评分功能。
- 以 GitCode 最新 `main` 为代码主基线，不修改桌面参考工程。
- 桌面工程只用于硬件参考，不自动合并其本地未提交修改。
- 实物硬件相关功能最终仍需连接 STM32F401RE 开发板验证。
