# git-offline

[English](README.md) · [下载正式版](https://github.com/ruicx/git-offline/releases/latest) · [二进制版使用指南](docs/guides/user_guide_zh.md)

## 1. 项目简介

**git-offline 让两台无法联网的机器通过可移动介质单向同步 Git 仓库。** 例如，外网团队在 `main` 上开发框架，内网团队在自己的分支上集成模型。外网把更新写入介质，内网从介质拉取更新，本地提交留在内网。两端各用普通工作仓库即可，无需架设 Git 服务。

```mermaid
flowchart LR
    W["外网仓库 · main"] -->|首次全量，后续追加增量| M[("离线介质")]
    M -->|内网只读| V{"校验通过？"}
    V -->|是| R["克隆或更新本地仓库"]
    V -->|否| S["停止导入，保留现有仓库"]
```

工具将提交打包为 Git Bundle，按固定提交复用子模块数据。介质可以带回外网继续追加，内网无需把任何数据写回介质。

> **当前为实验版本。** 请先用可丢弃的本地目录演练。介质格式可能变化，真实光盘、写入中断和系统级只读保护尚未验收。内网禁止写入时，还需由操作系统或硬件强制只读。

## 2. 安装与配置

两端先安装 Git（建议 2.33 及以上），再从 [GitHub Releases](https://github.com/ruicx/git-offline/releases/latest) 下载**同一版本**、适合各自主机的压缩包。无需编译器。

| 目标主机 | 压缩包后缀 |
| --- | --- |
| Windows x64 | `windows-x86_64.zip` |
| Linux x64 | `linux-x86_64.tar.gz` |
| Linux ARM64 | `linux-aarch64.tar.gz` |

Linux 包面向 glibc 2.31 及以上的系统。用 `uname -m` 和 `getconf GNU_LIBC_VERSION` 确认环境。

将压缩包解压到本地，保留 `bin` 中的两个程序。按实际解压路径设置当前终端的 PATH。

**Windows PowerShell**

```powershell
$env:Path = "C:\Tools\git-offline\bin;$env:Path"
Get-Command git-offline, git-remote-offline
git offline -h
```

**Linux**

```sh
export PATH="/opt/git-offline/bin:$PATH"
command -v git-offline git-remote-offline
git offline -h
```

Git 会自动找到这两个程序。查看命令帮助用 `git offline -h` 或 `git-offline --help`。`git offline --help` 会让 Git 查找单独安装的手册，Windows 上可能提示找不到 `git-offline.html`。

## 3. 离线同步

以下 PowerShell 示例用仓库外的空目录 `D:/transfer` 模拟介质。两端可以使用不同的挂载路径，只需保持项目名 `infra/demo` 一致。`disc` 是本地远程名称，无需手动创建 `infra/demo` 目录。

### 外网 · 初始化和发布

在完整的 SHA-1 工作仓库中先提交要发布的代码。确认本地 `main` 及可达历史都允许传入内网。未提交的改动和 Git LFS 外部对象不会随包传输。

在外网专用窗口中临时开启写入。每次新开发布窗口都要执行这两行，原有用户级 Git 配置会在该窗口中暂时不可见。

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
```

每张新介质只初始化一次。每个工作仓库只添加一次 `disc`。

```powershell
git offline media init D:/transfer
git remote add disc offline::D:/transfer/infra/demo
```

每次发布先在本机预估包大小。为元数据和文件系统留出余量。一次只允许一个写入进程。

```powershell
git offline media status D:/transfer
git offline push disc main --dry-run
```

确认容量足够后执行写入和校验。

```powershell
git offline push disc main
git offline media verify D:/transfer
```

校验通过后再交接。后续只追加快进更新，保留介质上的旧包，增量包可能依赖它们。

### 内网 · 校验后选择克隆或更新

**不要开启写权限，也不要执行 `media init`。** 每次收到介质后先运行以下命令。校验失败时停止导入，保留本地仓库，交由外网检查或重做介质。

```powershell
git offline media verify D:/transfer
git offline media list D:/transfer
```

**首次克隆**会递归检出子模块，离线地址自动命名为 `origin`。

```powershell
git offline clone offline::D:/transfer/infra/demo D:/work/demo
Set-Location D:/work/demo
```

下次收到更新，在这个仓库中运行 `git offline pull origin main`。

**已有仓库**可以保留原来的 `origin`。进入该仓库，首次添加 `disc`，确认当前分支并保存未提交的修改。若要将自己的提交变基到外网最新的 `main` 上，运行以下命令。

```powershell
git remote add disc offline::D:/transfer/infra/demo
git status -sb
git offline pull --rebase disc main
```

以后跳过 `remote add`。省略 `--rebase` 时只允许快进，使用 `--no-rebase` 可合并。主仓库集成成功后才更新子模块。

### 子模块与使用限制

- 可用 `git config --global offline.maxPushSize 100M` 限制单次写入量。核对预览后，`--allow-large` 仅对本次推送放宽大小限制。
- 默认检查可达历史中变更过的子模块引用，包括已删除的依赖。外网需要对应的完整对象库。只需保证发布点能检出时，预览和发布都加 `--tips-only`，主仓库历史仍完整。补齐依赖后可再次运行默认推送。
- 使用原生 Git 切换版本后，用 `git offline submodule update --from disc` 按索引中的固定提交递归检出子模块。新克隆的仓库将 `disc` 换成 `origin`。只有一个离线来源时可省略 `--from`。子模块处于分离 HEAD 状态。
- `media verify` 检查包内容和依赖链，不能认证发布者或自动修复损坏。请使用可信介质、路径和 Git 配置。当前不支持浅克隆源、多分支发布、独立子模块地址或独立快照。

容量限制、冲突处理和故障排查见[二进制版使用指南](docs/guides/user_guide_zh.md)。

## 4. 二次开发

### 源码结构与调用流程

以 `git offline pull disc main` 为例，Git 根据命令名启动命令行程序，再根据 `offline::` 地址启动远程助手。

```mermaid
sequenceDiagram
    participant C as git-offline
    participant G as Git
    participant H as git-remote-offline
    participant M as 离线介质
    C->>G: 拉取并集成 main
    G->>H: 查询并获取离线提交
    H->>M: 读取发布记录和数据包
    M-->>H: 返回包数据
    H-->>G: 完成对象导入
    G-->>C: 返回集成结果
    opt 主仓库集成成功
        C->>G: 按索引递归更新子模块
    end
```

| 要修改的功能 | 源码入口 |
| --- | --- |
| 命令、参数和操作顺序 | [cli.cc](src/cli.cc) |
| Git 远程助手协议和子进程 | [helper.cc](src/helper.cc)、[git.cc](src/git.cc) |
| 介质布局、打包、读取和校验 | [media.cc](src/media.cc) |
| 子模块发现和固定版本检出 | [submodules.cc](src/submodules.cc) |

先阅读[需求](docs/requirements.md)和[架构](docs/architecture.md)。修改行为时，在 [tests/](tests/) 中补充对应场景，使用临时仓库验证读端不改变介质内容。

### 构建和测试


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

提交前运行 `pre-commit run --all-files`，安装步骤见[钩子指南](docs/guides/pre_commit_hooks_zh.md)。

### CI 和发布

提交 PR、推送到 main 或手动触发时，CI 检查格式，运行 Clang 构建及 ASan、UBSan 测试，打包 Windows x64、Linux x64 和 Linux ARM64 三个版本。CI 解压后测试，验证 Windows 与两种 Linux 架构间的双向增量传输，再从离线克隆的项目重新构建。安装包保留 14 天。

只需要测试包时，使用 **Actions → CI → Run workflow**。要发布开发版时，打开 **Actions → Pre-release → Run workflow**，选择分支并运行。CI 全部通过后，GitHub 在选定的提交上创建预发布标签，并在预发布页面提供三个已测试的压缩包和 `SHA256SUMS`。最新正式版保持不变，重复运行不会覆盖已有版本。

版本号从 Git 历史推导，只采用 `v主版本.次版本.补丁版本` 格式的正式标签。标签 `v0.1.0` 对应 `0.1.0`，之后第 3 次提交的包名使用 `0.1.1.dev3+g1234abcd`，末尾为实际提交的短哈希。在正式标签所在提交手动预发布时，提交距离为零，例如 `0.1.1.dev0+g1234abcd`。首个正式标签之前使用 `0.1.0.dev提交数+g短哈希`。

推送版本标签会运行同一套检查。全部通过后，发布任务将已测试的三个压缩包和 `SHA256SUMS` 上传到 GitHub Releases，无需修改 CMake 版本号。
