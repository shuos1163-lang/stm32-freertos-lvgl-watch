# FreeRTOS 智能手表 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 以 GitCode 最新 `main` 为基线，将 STM32F401RE 智能手表改造成满足评分表要求的 FreeRTOS 五任务项目。

**Architecture:** LVGL 仅由最高优先级 `GuiTask` 操作，`TouchTask`、`RtcTask`、`SystemTask` 和 `HardwareLogTask` 通过队列、事件组、任务通知、互斥量和软件定时器协作。硬件驱动保持上游接口，新增薄封装处理时间校验、标准化延时和任务通信。

**Tech Stack:** STM32F401RE、STM32 HAL、FreeRTOS、LVGL 8.3.11、C11、GNU Arm Embedded Toolchain、Makefile

---

### Task 1: 建立 GitCode 主基线

**Files:**
- Preserve: `docs/superpowers/specs/2026-06-04-freertos-smart-watch-design.md`
- Preserve: `docs/superpowers/plans/2026-06-04-freertos-smart-watch.md`
- Modify: `.gitignore`
- Create: `docs/upstream-baseline.md`

- [ ] **Step 1: 暂存当前文档并克隆 GitCode 最新主分支**

将当前 `docs` 临时移出工作区，执行：

```powershell
git clone https://gitcode.com/m0_66776583/neckedf401re.git .
git switch -c feat/freertos-smart-watch
```

再恢复当前 `docs`。

- [ ] **Step 2: 记录可复现基线**

运行：

```powershell
git rev-parse origin/main
git remote -v
```

在 `docs/upstream-baseline.md` 记录上游地址、提交号和获取日期。

- [ ] **Step 3: 隔离上游构建产物**

在 `.gitignore` 中加入：

```gitignore
build/
MDK-ARM/**/*.o
MDK-ARM/**/*.d
MDK-ARM/**/*.axf
MDK-ARM/**/*.hex
MDK-ARM/**/*.map
MDK-ARM/**/*.htm
```

- [ ] **Step 4: 验证基线状态**

运行：

```powershell
git status --short
git log -1 --oneline origin/main
```

预期：仅设计、计划、基线文档和 `.gitignore` 为新改动。

### Task 2: 建立可测试的时间领域模型

**Files:**
- Create: `Core/Inc/watch_types.h`
- Create: `Core/Inc/watch_time.h`
- Create: `Core/Src/watch_time.c`
- Create: `tests/test_watch_time.c`
- Create: `tests/Makefile`

- [ ] **Step 1: 编写失败的时间校验测试**

测试必须覆盖：

```c
WatchTime_IsValid(&(WatchTime){2026, 6, 4, 12, 30, 59}) == true;
WatchTime_IsValid(&(WatchTime){2025, 2, 29, 12, 0, 0}) == false;
WatchTime_IsValid(&(WatchTime){2024, 2, 29, 23, 59, 59}) == true;
WatchTime_IsValid(&(WatchTime){2026, 13, 1, 0, 0, 0}) == false;
WatchTime_IsValid(&(WatchTime){2026, 6, 4, 24, 0, 0}) == false;
```

- [ ] **Step 2: 运行测试确认失败**

```powershell
make -C tests
```

预期：因 `watch_time.c` 或 API 尚未实现而失败。

- [ ] **Step 3: 实现最小时间模型**

`WatchTime` 包含 `year/month/day/hour/minute/second`。
实现：

```c
bool WatchTime_IsLeapYear(uint16_t year);
uint8_t WatchTime_DaysInMonth(uint16_t year, uint8_t month);
bool WatchTime_IsValid(const WatchTime *time);
```

- [ ] **Step 4: 运行主机测试确认通过**

```powershell
make -C tests clean
make -C tests
```

预期：全部时间测试通过。

### Task 3: 引入 FreeRTOS 内核并完成最小调度

**Files:**
- Create: `Middlewares/Third_Party/FreeRTOS/`
- Create: `Core/Inc/FreeRTOSConfig.h`
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/stm32f4xx_it.c`
- Modify: `Makefile`

- [ ] **Step 1: 将 FreeRTOS Kernel 官方源码加入工程**

加入 `tasks.c`、`queue.c`、`list.c`、`timers.c`、`event_groups.c`、
`portable/GCC/ARM_CM4F/port.c`、`portable/MemMang/heap_4.c` 和对应头文件。

- [ ] **Step 2: 配置 FreeRTOS**

关键配置：

```c
#define configUSE_PREEMPTION                 1
#define configTICK_RATE_HZ                   1000
#define configMAX_PRIORITIES                 6
#define configTOTAL_HEAP_SIZE                (32U * 1024U)
#define configUSE_MUTEXES                    1
#define configUSE_TIMERS                     1
#define configUSE_TASK_NOTIFICATIONS         1
#define configUSE_COUNTING_SEMAPHORES        1
#define configCHECK_FOR_STACK_OVERFLOW       2
#define configUSE_MALLOC_FAILED_HOOK         1
```

- [ ] **Step 3: 创建最小启动任务**

在 `main.c` 完成硬件初始化后创建一个临时启动任务并调用
`vTaskStartScheduler()`，裸机 `while (1)` 不再承载业务。

- [ ] **Step 4: 构建确认 FreeRTOS 端口接入正确**

```powershell
make clean
make -j4
```

预期：生成 `build/neckedf401re.elf`，无未定义的 SVC、PendSV、SysTick 符号。

### Task 4: 创建五任务架构和通信对象

**Files:**
- Create: `Core/Inc/watch_app.h`
- Create: `Core/Src/watch_app.c`
- Modify: `Core/Src/main.c`
- Modify: `Makefile`

- [ ] **Step 1: 定义优先级和通信对象**

定义：

```c
#define WATCH_PRIORITY_GUI       4U
#define WATCH_PRIORITY_TOUCH     2U
#define WATCH_PRIORITY_RTC       2U
#define WATCH_PRIORITY_SYSTEM    2U
#define WATCH_PRIORITY_LOG       1U
```

创建 `rtcTimeQueue`、`rtcSetQueue`、`logQueue`、`watchEventGroup`、
`lcdMutex`、`logMutex`、`screenOffTimer` 和五个任务。

- [ ] **Step 2: 实现创建失败处理**

任一对象或任务创建失败时调用统一错误处理，不允许带着空句柄启动调度器。

- [ ] **Step 3: 实现五个最小任务循环**

每个任务先输出启动日志，再使用 `vTaskDelayUntil()` 或阻塞式队列等待。
禁止业务任务使用 `HAL_Delay()`。

- [ ] **Step 4: 构建并静态检查**

```powershell
make clean
make -j4
rg -n "HAL_Delay" Core/Src/watch_app.c
```

预期：构建成功，`watch_app.c` 无 `HAL_Delay`。

### Task 5: 标准化驱动延时和 LCD 资源保护

**Files:**
- Create: `Core/Inc/watch_delay.h`
- Create: `Core/Src/watch_delay.c`
- Modify: `Core/Src/lcd_gc9a01.c`
- Modify: `Core/Src/cst816d.c`
- Modify: `lvgl/examples/porting/lv_port_disp.c`
- Modify: `Makefile`

- [ ] **Step 1: 实现统一延时封装**

实现 `Watch_DelayMs(uint32_t milliseconds)`：

- 调度器未启动时使用 HAL 时基等待。
- 调度器启动后使用 `vTaskDelay(pdMS_TO_TICKS(milliseconds))`。

- [ ] **Step 2: 替换驱动中的直接 HAL 延时**

将 LCD 和 CST816D 初始化/硬件复位延时替换为 `Watch_DelayMs()`。

- [ ] **Step 3: 在 LVGL 刷新路径使用 LCD 互斥量**

LCD flush 开始前获取 `lcdMutex`，完成后释放。非 GUI 任务不得直接刷新 LCD。

- [ ] **Step 4: 构建并检查延时规范**

```powershell
make clean
make -j4
rg -n "HAL_Delay" Core/Src/lcd_gc9a01.c Core/Src/cst816d.c Core/Src/watch_app.c
```

预期：构建成功，目标文件中不存在直接 `HAL_Delay()`。

### Task 6: 完成 RTC 采集与时间校准

**Files:**
- Modify: `Core/Inc/rtc_time.h`
- Modify: `Core/Src/rtc_time.c`
- Modify: `Core/Src/watch_app.c`
- Modify: `Core/Src/watch_time.c`
- Modify: `tests/test_watch_time.c`

- [ ] **Step 1: 增加失败测试覆盖 RTC 年份转换**

测试 HAL RTC 两位年份与完整年份 `2000..2099` 的转换，以及非法设置值被拒绝。

- [ ] **Step 2: 运行测试确认失败**

```powershell
make -C tests clean
make -C tests
```

- [ ] **Step 3: 扩展 RTC 驱动接口**

实现：

```c
HAL_StatusTypeDef RTC_ReadWatchTime(WatchTime *time);
HAL_StatusTypeDef RTC_SetWatchTime(const WatchTime *time);
```

读取时必须先读时间再读日期；写入前必须调用 `WatchTime_IsValid()`。

- [ ] **Step 4: 实现 RtcTask**

`RtcTask` 每秒读取时间并 `xQueueOverwrite(rtcTimeQueue, &time)`；
优先处理 `rtcSetQueue` 中的校准请求，写入成功后立即发布新时间。

- [ ] **Step 5: 运行测试和固件构建**

```powershell
make -C tests clean
make -C tests
make clean
make -j4
```

### Task 7: 完成 GUI 页面与动态表盘

**Files:**
- Create: `Core/Inc/watch_ui.h`
- Create: `Core/Src/watch_ui.c`
- Modify: `Core/Src/watch_app.c`
- Modify: `lvgl/examples/porting/lv_port_indev.c`
- Modify: `Makefile`

- [ ] **Step 1: 创建三个页面**

创建主表盘页、系统信息页和时间设置页。所有 LVGL 对象只在 `GuiTask` 中创建。

- [ ] **Step 2: 实现动态表盘**

`GuiTask` 非阻塞读取 `rtcTimeQueue`，更新年月日和时分秒标签，然后调用
`lv_timer_handler()`。

- [ ] **Step 3: 实现时间设置提交**

设置页保存按钮读取控件值，调用 `WatchTime_IsValid()` 后发送到 `rtcSetQueue`。
校验失败时在设置页显示错误信息。

- [ ] **Step 4: 实现双向页面切换**

使用 LVGL 手势实现主表盘、系统页和设置页之间左右双向循环切换。

- [ ] **Step 5: 检查 LVGL 单任务约束并构建**

```powershell
rg -n "lv_[a-zA-Z0-9_]+\\(" Core/Src -g "*.c"
make clean
make -j4
```

预期：业务 LVGL 调用只出现在 `watch_ui.c` 和 `GuiTask` 初始化/刷新路径。

### Task 8: 完成触控消抖、任务通知和自动息屏

**Files:**
- Modify: `Core/Src/watch_app.c`
- Modify: `lvgl/examples/porting/lv_port_indev.c`
- Create: `Core/Inc/watch_power.h`
- Create: `Core/Src/watch_power.c`
- Create: `tests/test_watch_power.c`
- Modify: `tests/Makefile`

- [ ] **Step 1: 编写失败的息屏状态测试**

测试屏幕开启、超时关闭、首次触摸只唤醒、后续触摸可操作。

- [ ] **Step 2: 运行测试确认失败**

```powershell
make -C tests clean
make -C tests
```

- [ ] **Step 3: 实现触控消抖**

`TouchTask` 每 20 ms 采样，连续两次按下或释放才改变稳定状态。
有效触摸设置事件组并通过任务通知唤醒 `GuiTask`。

- [ ] **Step 4: 实现软件定时器息屏**

有效触摸复位 `screenOffTimer`；定时器回调通知 `SystemTask`；
`SystemTask` 控制 PB8 背光并维护屏幕状态。

- [ ] **Step 5: 运行测试、构建和静态检查**

```powershell
make -C tests clean
make -C tests
make clean
make -j4
rg -n "xTimer|xEventGroup|xTaskNotify|Semaphore" Core/Src/watch_app.c
```

### Task 9: 完成日志、错误钩子和运行状态展示

**Files:**
- Modify: `Core/Src/watch_app.c`
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/syscalls.c`
- Modify: `Core/Src/watch_ui.c`

- [ ] **Step 1: 实现 HardwareLogTask**

所有业务任务通过固定长度 `logQueue` 发送日志；`HardwareLogTask` 获取 `logMutex`
后经 USART2 输出。

- [ ] **Step 2: 实现 FreeRTOS 错误钩子**

实现 `vApplicationStackOverflowHook()` 和 `vApplicationMallocFailedHook()`，
错误发生时关闭背光并进入明确错误状态。

- [ ] **Step 3: 在系统页显示 RTOS 信息**

系统页显示任务数量、系统运行时间和剩余堆空间，用于现场证明系统正在运行 FreeRTOS。

- [ ] **Step 4: 构建并检查警告**

```powershell
make clean
make -j4
```

预期：构建成功，无新增编译错误。

### Task 10: 完成项目文档和评分验收

**Files:**
- Create: `docs/WBS-12课时.md`
- Create: `docs/甘特图.md`
- Create: `docs/FreeRTOS任务架构图.md`
- Create: `docs/现场演示与答辩说明.md`
- Modify: `README.md`

- [ ] **Step 1: 编写 12 课时 WBS 和甘特图**

覆盖需求分析、驱动验证、FreeRTOS 移植、任务化、通信、UI、息屏、校时、
联调、测试、文档和答辩。

- [ ] **Step 2: 绘制任务架构和通信图**

使用 Mermaid 绘制五任务流向、队列、事件组、任务通知、互斥量和软件定时器。

- [ ] **Step 3: 编写现场演示与答辩说明**

按评分顺序给出实物演示步骤、串口预期日志、常见问题与答辩解释。

- [ ] **Step 4: 更新 README**

说明硬件接线、依赖、GNU Make 与 Keil 构建方法、烧录方式和复现基线。

- [ ] **Step 5: 完整验证**

```powershell
make -C tests clean
make -C tests
make clean
make -j4
rg -n "HAL_Delay" Core/Src
rg -n "while \\(1\\)" Core/Src/main.c Core/Src/watch_app.c
git status --short
```

预期：

- 主机测试全部通过。
- 固件生成 ELF/HEX/BIN。
- 业务任务中无 `HAL_Delay()`。
- `main.c` 不包含裸机业务大循环。
- 所有评分项均能在代码或文档中定位。

- [ ] **Step 6: 实物验证清单**

连接开发板后逐项确认：

1. 表盘稳定显示且每秒更新。
2. 三页面左右双向切换。
3. 触控无明显重复误触。
4. 30 秒自动息屏。
5. 首次触控唤醒，第二次触控操作。
6. 时间设置后 RTC 与表盘立即同步。
7. 串口输出五个任务及关键事件日志。
