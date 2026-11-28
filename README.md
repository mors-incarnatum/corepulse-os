# CorePulse OS

A unified C++20 Operating System Emulator combining a multithreaded preemptive/non-preemptive **Multitasking Kernel & Demand-Paging Virtual Memory Manager** with a real-time **60 FPS Dear ImGui + OpenGL 3.0 (GLSL 130) / GLFW 3.4 Desktop Environment**.

## Architecture & Directory Layout
- `src/common/`: Zero-dependency utilities (`ConfigTypes`, `StringUtils`, `TimeUtils`, executable-relative `PathResolver`).
- `src/kernel/`: Pure OS domain (`KernelContext`, `GlobalClock`, `MemoryManager`, `BackingStoreLogger`, `Scheduler`, `ProcessManager`, `Process`/`PCB`, `CommandGenerator`/`Commands`). Zero UI or controller dependencies.
- `src/controller/`: Application services (`OSKernelController`, `CliCommandParser`, `ReportFormatter`, `KernelSnapshots`).
- `src/ui/`: Presentation layer (`GUIApplication`, `UIManager`, `TextureCache`, and desktop/workspace `AWindow` views).
- `vendor/`: Isolated third-party dependencies (`imgui`, `glfw`, `stb`).
- `assets/`: UI icons and wallpaper loaded via executable-relative paths.
- `tests/`: Standalone headless kernel & controller test suite (`kernel_tests.cpp`).

## Key Features
- **5-Phase OS Lifecycle**: Realistic UEFI/BIOS POST & Kernel Boot sequence (`Space` / `Esc` to skip) -> Kernel Initialization -> System Services -> 60 FPS Compositor Main Loop -> Graceful RAII Shutdown.
- **Multiprocessor CPU Scheduler**: Configurable virtual CPU worker pool (`1..128` cores) supporting non-preemptive **FCFS** and fair-queue preemptive **Round Robin (`rr`)** scheduling, `GlobalClock` condition-variable tick synchronization, and active/idle CPU tick accounting.
- **Demand-Paged Virtual Memory**: Per-process page tables, FIFO frame eviction, cross-page-safe 16-bit (`uint16_t`) virtual memory `READ`/`WRITE`, preserved `MEMORY_ERROR` fault traps, $O(1)$ backing store restoration, and asynchronous `csopesy-backing-store.txt` audit logging.
- **Full Interactive CLI & Desktop Apps**:
  - **Interactive Terminal (`root:\>`)**: Supports `initialize`, `screen -s`, `screen -c`, `screen -r`, `screen -ls`, `scheduler-start` / `scheduler-test`, `scheduler-stop`, `process-smi`, `vmstat`, `report-util`, `clear`, `help`, and `exit`.
  - **Task Manager**: Live CPU/Memory utilization plots, `vmstat` metrics, and sortable `All Processes`, `Running`, `Waiting / Ready`, and `Finished / Crashed` tables.
  - **Process Inspector & Creator**: Live `SymbolTable` variable viewer, per-process output console, race-safe termination, and 1-click MO2 instruction templates.
  - **Memory & Backing Store Explorer**: Color-coded physical frame occupancy map, `vmstat` breakdown, and $O(1)$-tailed `csopesy-backing-store.txt` & `csopesy-log.txt` viewers.
  - **Kernel Configuration Editor**: Edit and sanitize `config.txt` parameters and hot-reinitialize the kernel at runtime.

## Building & Running (Windows x64)

### Prerequisites
- Visual Studio 2022 / 2026 (or Visual Studio Build Tools with C++ Desktop workload / MSVC `v145`).
- All dependencies (**Dear ImGui**, **GLFW 3.4 Win64**, **stb_image**) are vendored directly inside `vendor/`.

### Command Line Build & Tests
Run directly from the `corepulse-os` root directory:
```bat
build.bat debug
build.bat release
build.bat test
```
Or launch the interactive build & run menu from the `corepulse-os` root:
```bat
build.bat
```
