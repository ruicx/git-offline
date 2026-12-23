# git-offline

[English](README.md) · [需求](docs/requirements.md) · [架构](docs/architecture.md)

当前原型通过本地目录传输全量及增量 Bundle。请使用可丢弃的测试目录。盘上格式尚未稳定，尚未验证真实光盘、中断恢复或系统级只读保护。

## 构建和测试

需要 CMake 3.21+、C++17 编译器和 Git。离线构建前准备好固定版本的 CLI11 和 JSON 子模块。能访问上游时可运行 `git submodule update --init --recursive`。配置和编译只用本地文件。

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

将 `build/install/bin` 加入 PATH，让 Git 找到两个程序。

## 试用原型

使用完整的 SHA-1 测试仓库，当前分支为 `main`，历史中不含子模块。在仓库外准备空目录。以下 PowerShell 示例将写权限设置隔离在当前窗口的临时 Git 配置里，读端请另开窗口。

```powershell
$env:GIT_CONFIG_GLOBAL = New-TemporaryFile | Select-Object -ExpandProperty FullName
git config --global offline.allowWrite true
git offline media init D:/scratch
git remote add disc offline::D:/scratch/team/demo
git push --dry-run disc main
git push disc main
```

读端运行 `git clone offline::D:/scratch/team/demo`。外网提交并再次推送后，在克隆目录运行 `git pull --rebase origin main`。共享分支按团队约定选择合并方式。

目前已实现 `media init` 和原生 Git 的 `main` 快进传输，使用 Git blob ID 校验 Bundle 副本。多分支、递归依赖、快照、修复和增强同步命令仍在规划中。
