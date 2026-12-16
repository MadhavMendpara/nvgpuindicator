# nvgpuindicator

GPU Indicator shows the power state of an NVIDIA GeForce RTX 4050 Laptop GPU in the Windows x64 taskbar. It runs independently of Lenovo Legion Toolkit.

**Hardware support** is currently limited to PCI ID `10DE:28E1`. Other GPUs will appear disconnected. The target ID is defined in [src/gpu.h](src/gpu.h).

## Everyday use

[Download GPUIndicator.exe](https://github.com/MadhavMendpara/nvgpuindicator/releases/latest/download/GPUIndicator.exe) and run it directly on Windows x64. No installation is needed. The [latest release](https://github.com/MadhavMendpara/nvgpuindicator/releases/latest) includes a SHA-256 checksum for the unsigned executable.

If Windows puts the GPU icon under **^** in the taskbar, drag it next to the clock so you can see it without hovering.

![Enlarged tray icons for powered on, sleeping, disconnected and unavailable](docs/indicators.png)

| Icon | What Windows reported |
|---|---|
| Mint green | D0, powered on. This includes idle time with zero utilization. |
| Amber | D3, sleeping, or D1/D2, low power. |
| Gray with a slash | Disconnected or disabled. Hover to distinguish them. |
| Red with an exclamation mark | Unknown state or a device error. Hover for details. |

Click the GPU icon for **Refresh**, **Start at sign-in**, or **Exit**. Sign-in startup is off by default. If enabled, it uses the current user's Windows Run entry named GPUIndicator4050. Turn it off before moving or deleting the executable.

The program only observes the GPU. Continue using Legion Toolkit as usual for mode changes.

## Power and refresh behavior

The app checks for the display device with PCI vendor 10DE and device 28E1. It reads
Windows' [device power data](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-device-powerdata)
through Configuration Manager. It uses the last reported device power state, which can lag during transitions.
[D3 covers both D3hot and D3cold](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/device-sleeping-states).
An amber icon doesn't prove zero power draw. Toolkit may also report Powered Off while it is trying to eject the GPU.

The tray app never opens a GPU rendering context or loads NVAPI itself. It caches the device ID and reads the power state every 2 seconds while on and every 5 seconds in low power. Device changes trigger a rescan after a 400 ms settling delay. When disconnected or disabled, a backup scan runs once a minute. A resume triggers a fresh scan. There is no busy loop, network connection or persistent log.

## Build and diagnostics

Use [Zig 0.14.1](https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip) as a C++ compiler on Windows x64. The build script checks .tools\ziglang\zig.exe first, then zig.exe on PATH. Exit the tray app before replacing the executable. Run these commands from the repository root.

~~~powershell
# Compile and run state tests, then build the tray executable
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Tests

# After opening the app, confirm Windows registered the tray icon
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -CheckTray

# Print Windows' power state once, or every five seconds for five minutes
.\bin\check.exe
.\bin\check.exe --watch

# Optional one-shot NVIDIA comparison outside the tray app
.\bin\check.exe --compare
~~~

Only the optional comparison loads nvapi64.dll. It uses the private coprocessor query described by
[LLT's NvAPIWrapper](https://github.com/LenovoLegionToolkit-Team/NvAPIWrapper/tree/e6758b9a8194e5d5b65fca7190d3a0c1cab657b1/NvAPIWrapper/Native/GPU/Structures).
Driver support varies and this query could itself affect sleep. Raw values 0 and 2 correspond to Toolkit's powered-off states. Values 1 and 3 indicate power on. A negative result means the comparison was unavailable.

## Contributing and releases

Open a pull request against `main`. Keep it up to date, resolve review conversations and wait for **Windows x64 build and tests** to pass. Use squash or rebase to merge.

Each successful push to `main` publishes the Windows executable and `SHA256SUMS.txt`. Tags use `v0.1.<workflow run number>`, so pull request checks can leave gaps in the numbering.
