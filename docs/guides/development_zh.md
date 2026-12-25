# git-offline 开发与发布指南

[English](development.md)

修改行为前请先阅读[需求](../design/requirements.md)和[架构](../design/architecture.md)。改动功能时，在 [tests/](../../tests/) 中补充对应的临时仓库集成测试，并验证读端不会改变介质内容。

## 构建和测试

需要 CMake 3.21+、C++17 编译器和 Git。离线构建前需准备好固定版本的 CLI11 和 JSON 子模块；可访问上游时运行 `git submodule update --init --recursive`。配置和编译仅使用本地文件。

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

将 `build/install/bin` 加入 `PATH`，以便 Git 找到 `git-offline` 和 `git-remote-offline`。

## 编译诊断与 Sanitizer

默认将项目代码的编译告警视为错误。设置 `-DGIT_OFFLINE_WARNINGS_AS_ERRORS=OFF` 可保留告警并继续构建。各项运行时检查默认关闭。ASan 和 TSan 互斥，建议使用独立的构建目录。Linux CI 使用 Clang 分别运行以下两组集成测试：

```sh
cmake --preset dev -B build/asan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_ASAN=ON -DGIT_OFFLINE_ENABLE_UBSAN=ON
cmake --build build/asan
ctest --test-dir build/asan --output-on-failure

cmake --preset dev -B build/tsan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_TSAN=ON
cmake --build build/tsan
ctest --test-dir build/tsan --output-on-failure
```

MSVC 仅支持 ASan。单独开启 `GIT_OFFLINE_ENABLE_ASAN`，构建时使用 `--config RelWithDebInfo`，测试时使用 `-C RelWithDebInfo`，并确保 `PATH` 包含 MSVC 的 ASan 运行库目录。

提交前运行 `pre-commit run --all-files`，安装步骤见[提交前检查指南](pre_commit_hooks_zh.md)。

## CI 和发布

提交 PR、推送到 `main` 或手动触发时，CI 检查格式，运行 Clang 构建及 ASan、UBSan、TSan 测试，打包 Windows x64、Linux x64 和 Linux ARM64 三个版本。CI 解压后执行验证，测试 Windows 与两种 Linux 架构间的双向增量传输，并从离线克隆的仓库重新构建。安装包产物保留 14 天。

- **仅构建测试包**：运行 **Actions → CI → Run workflow**。
- **发布开发预发布版**：在 **Actions → Pre-release → Run workflow** 选择分支并运行。CI 全部通过后，GitHub 在选定提交上创建预发布标签，并上传三个已测试压缩包和 `SHA256SUMS`。最新正式版保持不变，重复运行不会覆盖已有版本。
- **发布正式版**：推送 `v主版本.次版本.补丁版本` 标签。CI 运行同一套检查，通过后自动发布三个已测试压缩包和 `SHA256SUMS` 到 GitHub Releases，无需修改 CMake 版本号。

### 版本号推导规则

版本号从 Git 历史推导，仅统计 `vMAJOR.MINOR.PATCH` 格式的正式标签：

- 标签 `v0.1.0` 对应 `0.1.0`。
- `v0.1.0` 之后第 3 次提交对应 `0.1.1.dev3+g1234abcd`（末尾为实际短哈希）。
- 在正式标签所在提交手动预发布时，提交距离为零，例如 `0.1.1.dev0+g1234abcd`。
- 首个正式标签之前使用 `0.1.0.dev<提交数>+g<短哈希>`。
