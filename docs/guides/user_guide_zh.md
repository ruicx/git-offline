# git-offline 二进制版使用指南

[English](user_guide.md)

拿到程序后，两端都需要安装 Git。无需下载项目源码或安装编译器。**内网用户完成第 1 节后直接看第 3 节**，不要初始化介质或开启写入。

当前版本可发布完整 SHA-1 工作仓库的本地分支，支持快进更新和递归子模块。请先用可丢弃的本地目录演练。介质格式仍在试验，真实光盘、断电恢复和系统级只读保护尚未验收。两端请使用同一版程序，保留源仓库和备份。

## 1. 两端各安装一次

两端选择同一版本，按各自主机的系统和 CPU 架构下载。建议使用 Git 2.33 或更新版本。Linux 下在目标机运行 `uname -m`、`getconf GNU_LIBC_VERSION` 和 `git --version` 确认环境。

| 目标机 | 压缩包后缀 |
| --- | --- |
| Windows x64 | `windows-x86_64.zip` |
| Linux x64 | `linux-x86_64.tar.gz` |
| Linux ARM64（包括 aarch64 的昇腾 910B 主机） | `linux-aarch64.tar.gz` |

Linux 包面向 glibc 2.31 及以上的发行版，静态链接 C++ 和 GCC 运行库，无需 NPU 驱动。更早的 glibc 和 musl 系统不在支持范围内。下载后建议对照同版本的 `SHA256SUMS` 校验完整性（Linux 可用 `sha256sum -c --ignore-missing SHA256SUMS`，Windows PowerShell 可用 `Get-FileHash`），然后解压到本地并使用其中的 `bin` 目录。

把程序复制到本机，例如 `C:\Tools\git-offline\bin`。若只收到两个程序，放进同一目录即可。

| Windows 文件 | 用途 |
| --- | --- |
| `git-offline.exe` | 执行 `git offline` 命令 |
| `git-remote-offline.exe` | 由 Git 自动调用，读取和发布 `offline::` 地址 |

在 PowerShell 中把**含两个程序的目录**加入当前窗口的 PATH，再检查能否找到它们。

```powershell
$env:Path = "C:\Tools\git-offline\bin;$env:Path"
git --version
Get-Command git-offline, git-remote-offline
git offline -h
```

确认显示两个程序的预期路径，帮助中有 `media`、`clone`、`submodule`、`push`、`pull`。换窗口后需重新设置 PATH，或将该目录加入用户环境变量并重新打开终端。Linux 使用对应的无扩展名程序，确保两者可执行，运行 `export PATH="/opt/git-offline/bin:$PATH"` 后检查 `git offline -h`。

下文以已存在的介质根目录 `E:/` 和项目 `infra/demo` 为例。地址 `offline::E:/infra/demo` 由协议、介质根目录、命名空间和仓库名组成。无需创建 `infra/demo` 文件夹。用本地目录演练时，将所有 `E:/` 换成例如 `D:/transfer/`。工作仓库和程序放在介质之外。

### Git 如何找到这两个程序

把两个程序所在的目录加入 PATH 即可，无需注册插件或设置 Git 别名。Git 根据命令名和远程地址分别选择程序。

- **外部子命令**。运行 `git offline media list E:/` 时，Git 按 `git-<子命令>` 的命名约定查找 `git-offline.exe`，将剩下的参数原样传给它。直接运行 `git-offline.exe media list E:/` 也能列出介质上的仓库。
- **远程传输助手（Remote Helper）**。假设 `disc` 指向 `offline::E:/infra/demo`。运行 `git ls-remote disc` 时，Git 根据 `offline::` 前缀启动 `git-remote-offline.exe disc E:/infra/demo`，通过标准输入和输出与它交换请求和结果。`disc` 只是本地名称，改成 `origin` 也能使用相同协议。详见 [Git Remote Helper 文档](https://git-scm.com/docs/gitremote-helpers)。

一次操作可能用到两个程序。例如 `git offline pull disc main` 先启动 `git-offline.exe`，它再调用 Git 拉取主仓库。Git 访问 `offline::` 地址时会启动传输助手。主仓库集成成功后，命令行程序继续更新子模块。

**可选验证**。在已经配置离线来源的仓库中接入介质，执行以下只读命令。如果离线来源名为 `origin`，将 `disc` 换成 `origin`。

```powershell
$previousTrace = $env:GIT_TRACE
try {
    $env:GIT_TRACE = "1"
    git offline -h
    git ls-remote disc
} finally {
    $env:GIT_TRACE = $previousTrace
}
```

跟踪输出中应分别出现 `exec: git-offline` 和 `exec: git-remote-offline`。如果帮助正常但第二条命令找不到助手，请检查 `Get-Command git-remote-offline` 的结果。

## 2. 外网发布

### 首次准备

仅在外网的专用终端窗口执行。第一行将全局 Git 配置临时指向本机空文件，窗口内原有的用户级 Git 配置也会暂时不可见。请先在平时的窗口完成代码提交，发布完关闭这个专用窗口。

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

首次使用一张新介质时执行一次初始化。`media init` 会自动创建缺失的目标目录及其父目录。已有 `git-offline/` 的介质直接复用。每个项目首次使用时，在其工作仓库中添加名为 `disc` 的远程地址。

```powershell
git offline media init E:/
Set-Location D:/work/demo
git remote add disc offline::E:/infra/demo
```

### 每次发布

在外网仓库执行。换了窗口先重新设置 PATH 和临时写权限。确认所选分支的提交及其可达历史允许传入内网。未提交文件、独立权重和 Git LFS 外部对象不会随之传输。

- `git offline push disc` 发布当前分支。处于分离 HEAD 时，请显式指定本地分支，例如 `git offline push disc dev`，或使用 `--all`。
- 用 `git offline push disc --all --dry-run` 预览全部本地分支，注意检查临时分支。确认后执行 `git offline push disc --all` 或原生 `git push disc --all`。不包含标签和远程跟踪引用。删除本地分支不会删除介质上的分支。
- 各分支共用一个增量包，递归收集各自固定的子模块版本。两种推送命令默认只收集各分支发布点的递归依赖，增强命令也可显式指定 `--tips-only`。
- 向旧介质追加发布前，两端都要升级两个程序。新版可以读取旧单分支记录，旧版无法读取新发布记录。

以下以发布 `main` 为例。

```powershell
git log -1 --oneline main
git offline media status E:/
git offline push disc main --dry-run
```

预览只在本机打包。确认容量足够并为文件系统和元数据留出余量，再执行发布和校验。每次只使用一个写入进程。

```powershell
git offline push disc main
git offline media verify E:/
git offline media list E:/
```

看到 `Verified` 且列表中的 `infra/demo` 提交与本地 `git rev-parse main` 一致后再交接。重复发布同一版本且覆盖范围不变时显示 `Everything up-to-date`。使用光盘时等系统完成写入并安全弹出，在读端重新校验。

- **默认范围**。保留主仓库完整可达历史，旧版依赖可能不齐。浅子模块保留固定提交可达的已有历史和浅边界。当前发布点各级子模块的固定提交仍须在本机可用。
- **补齐历史依赖**。如需覆盖历史版本（包括后来删除的子模块），先补齐本地依赖历史，再在预览和推送时加 `--full-history`。即使主分支没有移动，也可执行 `git offline push disc main --full-history` 补齐。该选项与 `--tips-only` 互斥。
- **限制写入量**。可在专用窗口执行 `git config --global offline.maxPushSize 100M`。核对预览后加 `--allow-large` 仅放行本次大小限制，仍会检查写权限和可用空间。

## 3. 内网读取

使用未开启写入权限的窗口。不要执行 `media init`。需要强制只读时由系统限制写入。先检查介质并记下项目名称和提交。

```powershell
git offline media verify E:/
git offline media list E:/
```

校验失败就停止交接并保留现有仓库，交由外网检查或重新制作介质。校验能发现数据损坏，不能认证发布者或自动修复数据。

### 新建仓库和更新已有仓库，二选一

**新建仓库**。目标目录应为空或尚未创建。克隆会递归检出固定版本的依赖，离线地址名为 `origin`。

```powershell
git offline clone offline::E:/infra/demo D:/work/demo
Set-Location D:/work/demo
git remote -v
```

以后收到更新，在该仓库运行 `git offline pull origin main`。

**已有内网仓库**。保留原有的内网 `origin`（如 Forgejo、GitLab），首次添加 `disc`。如果已经配置过，跳过 `remote add`。先确认当前分支是要接收更新的分支，并保存本地修改。

```powershell
Set-Location D:/work/demo
git remote -v
git remote add disc offline::E:/infra/demo
git status -sb
git offline pull disc main
```

### 更新策略和结果检查

克隆默认检出首次发布中的 `main`，若当时没有 `main`，则选按 Git 引用名排序的第一个分支。后续发布不改变默认分支。用 `git fetch disc` 更新远程跟踪分支，再用 `git branch -r` 查看。集成其他分支可用 `git offline pull disc dev`，省略拉取分支时仍选 `main`。

下表中 `main` 是介质上的来源分支，更新会集成到**当前本地分支**。按情况选择一条命令。新克隆的用户把 `disc` 换成 `origin`。

| 情况 | 命令 |
| --- | --- |
| 默认只允许快进，分叉时停止 | `git offline pull disc main` |
| 个人分支上有未共享的业务提交，需重放到新版框架上 | `git offline pull --rebase disc main` |
| 已共享的分支，团队允许合并 | `git offline pull --no-rebase disc main` |

更新后运行 `git status -sb` 和 `git submodule status --recursive`。子模块行首的空格表示版本匹配。若出现 `-`、`+` 或 `U`，分别检查是否尚未初始化、版本不匹配或有冲突。变基或合并后，本地 HEAD 可能与介质提交不同。工具不会自动推送到内网远端。

## 4. 常见问题

| 现象 | 处理 |
| --- | --- |
| 找不到命令或 remote helper | 检查 PATH 是否指向含两个程序的目录。查看帮助用 `git offline -h`。 |
| 盘符变成 F | 在工作仓库执行 `git remote set-url disc offline::F:/infra/demo`。先用 `git remote -v` 确认名称，勿改动已有的内网远端地址。 |
| `Read-only mode` | 内网保持只读。外网检查是否在已授权的专用窗口中操作。 |
| 主仓库变基冲突 | 查看 `git status`，解决冲突并暂存后执行 `git rebase --continue`，或用 `git rebase --abort` 取消。完成集成后再更新子模块。 |
| `Main integrated` 或子模块有本地修改 | 主仓库已完成集成。保存子模块修改或补齐依赖后执行 `git offline submodule update --from disc`，无需重复拉取。 |
| 多个离线来源 | 用 `--from disc` 明确指定子模块来源。只有一个时可以直接执行 `git offline submodule update`。 |

子模块按父仓库索引固定的提交检出，处于分离 HEAD 状态。手工切换主仓库版本后也可单独运行子模块更新。当前版本尚不支持独立依赖寻址、快照和自动修复。
