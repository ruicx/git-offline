# 提交前检查

[English](pre_commit_hooks.md)

准备 pre-commit 和 Bash 4 或更高版本。Windows 上应让 Git for Windows 的 Bash 在 PATH 中排在 WSL 启动器之前。在 Git 工作区执行 `pre-commit install` 和 `pre-commit run --all-files`。首次运行可能需要联网，离线开发前请准备好各检查工具的固定版本环境。

## git-offline-include-guards

执行 `pre-commit run git-offline-include-guards --files src/media/reader.h`。使用时将示例路径替换为实际头文件。

仓库相对路径前加 `git_offline/`。对于 `include/git_offline/` 下的公开头文件，只去掉开头的 `include/`。将结果转为大写，标点替换为下划线，末尾再加一个下划线。以 `src/media/reader.h` 为例：

```cpp
#ifndef GIT_OFFLINE_SRC_MEDIA_READER_H_
#define GIT_OFFLINE_SRC_MEDIA_READER_H_

#endif  // GIT_OFFLINE_SRC_MEDIA_READER_H_
```

检查会拒绝 `#pragma once`，跳过 `build/` 和 `third_party/`。
