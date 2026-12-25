# git-offline

[二进制版使用指南](docs/guides/user_guide_zh.md)

[English](README.md) · [需求](docs/requirements.md) · [架构](docs/architecture.md)

当前原型通过本地目录传输全量及增量 Bundle。请使用可丢弃的测试目录。盘上格式尚未稳定，尚未验证真实光盘、中断恢复或系统级只读保护。

## CI 和发布

提交 PR、推送到 main 或手动触发时，CI 检查格式，运行 Clang 构建及 ASan、UBSan 测试，打包 Windows x64、Linux x64 和 Linux ARM64 三个版本。CI 解压后测试，验证 Windows 与两种 Linux 架构间的双向增量传输，再从离线克隆的项目重新构建。安装包保留 14 天。

只需要测试包时，使用 **Actions → CI → Run workflow**。要发布开发版时，打开 **Actions → Pre-release → Run workflow**，选择分支并运行。CI 全部通过后，GitHub 在选定的提交上创建预发布标签，并在预发布页面提供三个已测试的压缩包和 `SHA256SUMS`。最新正式版保持不变，重复运行不会覆盖已有版本。

版本号从 Git 历史推导，只采用 `v主版本.次版本.补丁版本` 格式的正式标签。标签 `v0.1.0` 对应 `0.1.0`，之后第 3 次提交的包名使用 `0.1.1.dev3+g1234abcd`，末尾为实际提交的短哈希。在正式标签所在提交手动预发布时，提交距离为零，例如 `0.1.1.dev0+g1234abcd`。首个正式标签之前使用 `0.1.0.dev提交数+g短哈希`。

推送版本标签会运行同一套检查。全部通过后，发布任务将已测试的三个压缩包和 `SHA256SUMS` 上传到 GitHub Releases，无需修改 CMake 版本号。

## 构建和测试

需要 CMake 3.21+、C++17 编译器和 Git。离线构建前准备好固定版本的 CLI11 和 JSON 子模块。能访问上游时可运行 `git submodule update --init --recursive`。配置和编译只用本地文件。

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

将 `build/install/bin` 加入 PATH，让 Git 找到两个程序。

### 编译诊断

默认将项目代码的编译告警视为错误。设置 `-DGIT_OFFLINE_WARNINGS_AS_ERRORS=OFF` 可保留告警并继续构建。各项运行时检查默认关闭。ASan 和 TSan 互斥，建议使用独立的构建目录。Linux CI 用 Clang 分别运行以下两组集成测试。

```sh
cmake --preset dev -B build/asan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_ASAN=ON -DGIT_OFFLINE_ENABLE_UBSAN=ON
cmake --build build/asan
ctest --test-dir build/asan --output-on-failure

cmake --preset dev -B build/tsan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_TSAN=ON
cmake --build build/tsan
ctest --test-dir build/tsan --output-on-failure
```

MSVC 仅支持 ASan。单独开启 `GIT_OFFLINE_ENABLE_ASAN`，构建时使用 `--config RelWithDebInfo`，测试时使用 `-C RelWithDebInfo`，并确保 PATH 包含 MSVC 的 ASan 运行库目录。

## 外网发布

从完整的 SHA-1 工作仓库发布本地 `main`，提前在仓库外准备空目录。下面的 PowerShell 示例只在当前窗口使用临时全局配置。每张介质只初始化一次，之后提交新代码再执行推送。

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
git offline media init D:/scratch
git remote add disc offline::D:/scratch/team/demo
git offline push disc main --dry-run
git offline push disc main
git offline media verify D:/scratch
```

- 默认检查可达历史中发生变化的子模块引用，包括后来删除的依赖。每个依赖都需要完整的本地对象库。缺失历史依赖时会报告路径和提交。
- 若本次只要求发布点能递归检出，显式运行 `git offline push disc main --tips-only`。主仓库历史仍完整，早期版本的子模块可能缺失。准备好依赖后，再运行不带该参数的增强推送即可补齐历史。分支没变化时，原生 Git 可能跳过推送。
- `--dry-run` 在本机生成临时包，报告数据包字节数。还需为元数据和文件系统留出空间。可用 `git config --global offline.maxPushSize 100M` 限制单次写入。确认后加 `--allow-large` 只放行本次大小限制。

## 内网读取

另开未启用写权限的窗口，使用绝对介质地址和本地目标目录。最后一条命令用于个人分支获取后续更新。

```powershell
git offline media list D:/scratch
git offline media status D:/scratch
git offline clone offline::D:/scratch/team/demo reader
cd reader
git offline pull --rebase origin main
```

已有仓库只需按外网示例添加 `disc`，再运行 `git offline pull --rebase disc main`。已有 `origin` 保持不变。省略合并策略时只允许快进，显式指定 `--no-rebase` 时允许合并。主仓库集成失败会在更新子模块前停止。

通过原生 Git 切换版本后，或保存本地修改后需要重试时，运行 `git offline submodule update --from disc`。新克隆的仓库将 `disc` 换成 `origin`。只有一个离线来源时可省略 `--from`。子模块按索引固定的提交检出，处于分离 HEAD 状态。原生 Git 的 clone 和 pull 本身不执行这一步。增强命令将 Git 传输协议限制为 `offline`。请使用可信本机路径和 Git 配置。

## 原型边界

介质按固定提交复用依赖包。`media verify` 通过 Git blob ID 校验记录中的数据包并检查依赖前置链，无法认证发布者或修复损坏。每次只使用一台写入机器。两端使用相同版本和全新测试介质。当前尚未提供依赖仓库独立寻址、多分支发布、浅克隆源支持、自动恢复、独立快照和生产环境的强制只读保障。
