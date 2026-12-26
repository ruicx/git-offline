# git-offline

[English](README.md) · [下载正式版](https://github.com/ruicx/git-offline/releases/latest) · [二进制版使用指南](docs/guides/user_guide_zh.md) · [开发与发布指南](docs/guides/development_zh.md)

## 项目简介

**git-offline 让两台无法联网的机器通过可移动介质单向同步 Git 仓库。** 例如，外网团队在 `main` 上开发框架，内网团队在自己的分支上集成模型，外网更新写入介质，内网拉取集成，本地提交留在内网。

```mermaid
flowchart LR
    W["外网仓库 · main"] -->|首次全量，后续追加增量| M[("离线介质")]
    M -->|内网只读| V{"校验通过？"}
    V -->|是| R["克隆或更新本地仓库"]
    V -->|否| S["停止导入，保留现有仓库"]
```

- **严格单向只读**：内网不向介质写回任何数据，保留本地私有提交与原有内网 `origin`。
- **增量传输 + 递归子模块**：按固定提交自动复用子模块历史，每次仅追加新增 Git Bundle。
- **原生 Git 体验，无需服务端**：两端使用普通工作仓库，通过 `git offline` 和 `offline::` 地址直接集成。
- **跨平台开箱即用**：提供 Windows x64、Linux x64、Linux ARM64 预编译包，无需安装编译器。

> **当前为实验版本。** 请先用可丢弃的本地目录演练。介质格式可能变化，真实光盘、写入中断和系统级只读保护尚未验收；内网强制只读请配合操作系统或硬件落实。

## 安装与配置

两端先安装 Git（建议 2.33 及以上），再从 [GitHub Releases](https://github.com/ruicx/git-offline/releases/latest) 下载**同一版本**、适合各自主机的压缩包。

| 目标主机 | 压缩包后缀 |
| --- | --- |
| Windows x64 | `windows-x86_64.zip` |
| Linux x64 | `linux-x86_64.tar.gz` |
| Linux ARM64 | `linux-aarch64.tar.gz` |

Linux 包面向 glibc 2.31 及以上系统（可用 `uname -m` 和 `getconf GNU_LIBC_VERSION` 确认）。解压到本地，保留 `bin` 中的两个程序，并将 `bin` 加入 `PATH`：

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

查看帮助请使用 `git offline -h` 或 `git-offline --help`（`git offline --help` 会触发 Git 查找独立手册页）。

## 快速上手

以下示例用仓库外的空目录（Windows 如 `D:/transfer`，Linux 如 `/mnt/transfer`）模拟介质。两端挂载路径可以不同，只需保持逻辑项目名 `infra/demo` 一致。

### 外网 · 初始化和发布

先在完整的 SHA-1 工作仓库中提交代码。在外网专用窗口中临时开启写入（临时文件会隐藏该窗口原有的用户级 Git 配置）：

**Windows PowerShell**

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
```

**Linux**

```sh
export GIT_CONFIG_GLOBAL="$(mktemp)"
git config --global offline.allowWrite true
```

每张新介质初始化一次。`media init` 会自动创建缺失的目标目录及其父目录。每个工作仓库添加一次 `disc` 远端。

```sh
git offline media init D:/transfer
git remote add disc offline::D:/transfer/infra/demo
```

用 `git offline push disc` 发布当前分支，用 `git offline push disc dev` 指定分支。发布全部本地分支前，先用 `git offline push disc --all --dry-run` 预览，再执行 `git offline push disc --all`。标签和远程跟踪引用不在发布范围内。向旧介质追加发布前，请先在两端升级两个程序。

每次发布先在本机检查容量并预览包大小，确认后再写入并校验（同一时间只允许一个写入进程）：

```sh
git offline media status D:/transfer
git offline push disc main --dry-run
git offline push disc main
git offline media verify D:/transfer
```

校验通过后再交接。后续推送只追加快进增量，请保留介质上的旧包，后续增量可能依赖它们。

### 内网 · 校验后克隆或更新

**不要开启写权限，也不要执行 `media init`。** 收到介质后先校验，失败则停止导入并保留本地仓库。

```sh
git offline media verify D:/transfer
git offline media list D:/transfer
```

- **首次克隆**（自动递归检出固定版本子模块，离线远端命名为 `origin`）：

  ```sh
  git offline clone offline::D:/transfer/infra/demo D:/work/demo
  cd D:/work/demo
  # 后续更新：git offline pull origin main
  ```

- **已有仓库**（保留原有 `origin`，将本地私有提交变基到外网最新 `main`）：

  ```sh
  git remote add disc offline::D:/transfer/infra/demo   # 每个仓库只需执行一次
  git status -sb
  git offline pull --rebase disc main
  ```

省略 `--rebase` 时仅允许快进，使用 `--no-rebase` 可合并。主仓库集成成功后才更新子模块。

完整的 `SHA256SUMS` 校验、`offline.maxPushSize` / `--allow-large`、`--full-history`、单独更新子模块、冲突处理与故障排查见[二进制版使用指南](docs/guides/user_guide_zh.md)。

## 当前限制

- 支持创建分支和快进更新。暂不支持标签、分支删除、独立子模块地址或独立快照。
- 主仓库需为完整的 SHA-1 仓库。两种推送命令均保留主仓库完整可达历史，默认递归收集各分支发布点的子模块，保留浅子模块的已有历史和浅边界。
- 需要历史依赖时执行 `git offline push disc main --full-history`，子模块需补齐历史。未提交改动和外部 Git LFS 对象不会随包传输。
- `media verify` 仅校验包完整性与依赖链，不能认证发布者或自动修复损坏。
- 子模块按父仓库索引固定提交检出，处于分离 HEAD 状态。

## 二次开发

以 `git offline pull disc main` 为例，Git 按命令名启动命令行程序，按 `offline::` 地址启动远程助手：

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

准备好固定版本子模块（`git submodule update --init --recursive`）后，即可使用 CMake 3.21+ 和 C++17 编译器离线构建和测试：

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

更多说明见[需求](docs/design/requirements.md)、[架构](docs/design/architecture.md)、[开发与发布指南](docs/guides/development_zh.md)（Sanitizer、CI 与发版流程）以及[提交前检查指南](docs/guides/pre_commit_hooks_zh.md)。
