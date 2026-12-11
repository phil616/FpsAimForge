# FpsAimForge

FpsAimForge 是一款开源瞄准训练器，方便你创建训练场景、调整难度和灵敏度，并比较每次训练的成绩。

- [在 Steam 上游玩](https://store.steampowered.com/app/5165380/FpsAimForge/)
- [下载发行版本](https://github.com/mjohns/FpsAimForge/releases)
- [Reddit 社区](https://www.reddit.com/r/FpsAimForge/)
- [Discord 社区](https://discord.gg/jQ2XCRK8YB)
- [YouTube 频道](https://www.youtube.com/@FpsAimForge)

## 设计目标

- 简化场景创建和编辑。
- 方便在不同难度和灵敏度下反复练习、跟踪进步并逐步提高训练强度。
- 通过自研渲染引擎和本地优先的设计，提供高性能的离线训练。
- 控制下载体积。程序自带训练列表和场景，下载后即可使用，无需另行下载运行时。

## 训练功能

- 灵敏度、主题和准星等设置可按场景单独保存。
- 按住 S 打开快捷设置，松开即保存。按住 S 并滚动滚轮可调整灵敏度。[操作演示](https://www.youtube.com/watch?v=PHVEZ-ijGzM)
- 按住 C 并滚动滚轮可调整准星大小。
- 在统计页面可以回看上一次训练。
- 跟枪场景直接按命中时间占比计分。计时精确到微秒，命中判定的频率取决于每秒状态更新次数。
- 每个场景都可以生成目标更小或移动更快的变体，例如名称带有 `x%Smaller` 或 `x%Faster` 的版本。在变体选择窗口中即可调整这些参数。

## 特色场景与规则

- **中心跟踪**根据准星离目标中心的距离计分。
- **未命中时移除**可以在脱靶时移除离准星最近的目标。
- **切换目标**支持让目标半径随剩余生命减少而缩小。
- 切换目标时也可以依靠声音把握时机。当目标生命低于指定比例时会播放击破音效，此后移开准星即可移除目标，并按已造成的伤害比例得分。

## 场景与资源包

场景和训练列表通过资源包分发。同一资源包中的项目共享名称前缀，例如 AF 包中的 `AF Clicking` 和 `AF Reflex Click`。这样可以避免分享资源包时出现重名。资源包位于用户数据目录的 `bundles` 文件夹中，可从设置页打开。

## 技术概览

FpsAimForge 使用 C++、SDL3 的 GPU API 和 ImGui 开发。程序使用 SQLite 存储统计数据和设置，场景及其他配置采用可序列化为 JSON 的 Protocol Buffers。

自研引擎将状态更新与渲染分开。原项目给出的性能示例为每秒渲染 5000 帧，或在渲染上限为 1200 FPS 时，每秒执行 50 万次状态更新，包括事件轮询和命中检测。训练结束后可在“性能”页查看最慢一帧的耗时。原项目记录的典型最慢帧耗时折算约为 1300 FPS。

## 构建与测试

项目使用 CMake 和 Ninja 构建。

在 Windows 上安装 Visual Studio，勾选“使用 C++ 的桌面开发”工作负载，一并安装 CMake 和 Ninja。用 Visual Studio 打开项目文件夹，构建 `FpsAimForge.exe` 目标。

在类 Unix 系统上，请先安装 C++ 编译器、CMake 和 [Ninja](https://ninja-build.org/)，然后构建并运行程序。

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FpsAimForge && ./build/bin/FpsAimForge
```

如需构建 Protocol Buffers 编译器，可运行以下命令。

```bash
cmake --build build --target protoc
ls build/bin/protoc
```

运行 `test.sh` 可执行测试，也可以传入筛选条件。手动运行测试的命令如下。

```bash
cmake --build build --target FpsAimForgeTests
cd build
ctest
```

## 通过 GitHub Actions 构建 Windows 版

推送分支后，GitHub Actions 会自动构建 Windows x64 版。工作流进入默认分支后，也可以在 **Actions → Build Windows → Run workflow** 手动构建。

构建成功后，在该次运行的 **Artifacts** 中下载 `FpsAimForge-windows-x64`。解压整个压缩包，然后运行 `FpsAimForge.exe`。程序会从同目录下的 `resources` 和 `shaders` 载入中文字体、训练内容及着色器。
