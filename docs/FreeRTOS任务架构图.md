# FreeRTOS 任务架构与通信

## 任务优先级

| 任务 | 优先级 | 职责 |
|---|---:|---|
| GuiTask | 4 | 唯一操作 LVGL 和 LCD 的业务任务 |
| TouchTask | 2 | 触控硬件采集、消抖、唤醒判断 |
| RtcTask | 2 | 接收 RTC 软件定时器通知，采集时间并处理校准 |
| SystemTask | 2 | 背光和系统状态管理 |
| HardwareLogTask | 1 | 统一执行 USART2 硬件日志输出 |

评分表指定的优先级关系为 `GUI > RTC = 系统 > 日志`。触控任务与 RTC、
系统管理任务同级，不改变该关系；硬件日志任务同时覆盖“五任务”中的硬件驱动
服务和优先级要求中的日志任务。

## 通信结构

```mermaid
flowchart LR
    Touch[TouchTask] -->|触控快照队列| GUI[GuiTask]
    Touch -->|任务通知| GUI
    Touch -->|触控事件位| EG[事件组]
    Touch -->|复位| Timer[息屏软件定时器]
    Timer -->|任务通知| System[SystemTask]
    System -->|PB8| Backlight[背光]
    RtcTimer[RtcSample软件定时器] -->|任务通知| RTC
    RTC[RtcTask] -->|时间队列| GUI
    GUI -->|校准队列| RTC
    GUI -->|LCD互斥量| LCD[SPI LCD]
    GUI --> LogQ[日志队列]
    Touch --> LogQ
    RTC --> LogQ
    System --> LogQ
    LogQ --> Log[HardwareLogTask]
    Log -->|日志互斥量| UART[USART2]
```

## 设计原则

- LVGL 非线程安全，因此所有 LVGL 对象只能由 `GuiTask` 创建和修改。
- LCD 刷新持有 `lcdMutex`，避免多任务资源冲突造成花屏。
- RTC 采样由 `RtcSample` 周期软件定时器触发，`RtcTask` 读取硬件后通过队列发送给 GUI。
- RTC 数据和校准请求通过队列传递，不由 GUI 直接读取或写入硬件。
- 自动息屏依托 FreeRTOS 单次软件定时器，回调只发送任务通知。
- 所有周期任务使用 `vTaskDelayUntil()` 或阻塞式 RTOS API。
