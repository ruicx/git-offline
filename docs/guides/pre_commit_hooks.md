# Pre-commit checks

[中文](pre_commit_hooks_zh.md)

Use pre-commit and Bash 4 or later. On Windows, put Git for Windows Bash
before the WSL launcher on PATH. In a Git checkout run `pre-commit install`
then `pre-commit run --all-files`. Prepare the pinned hook environments
before working offline. The first run may need network access.

## git-offline-include-guards

Run `pre-commit run git-offline-include-guards --files src/media/reader.h`.
Use an existing header path when trying this example.

Prefix the repository path with `git_offline/`. For public headers under
`include/git_offline/` drop only `include/` instead. Uppercase the result,
replace punctuation with underscores and append an underscore.
For `src/media/reader.h` use the following guard.

```cpp
#ifndef GIT_OFFLINE_SRC_MEDIA_READER_H_
#define GIT_OFFLINE_SRC_MEDIA_READER_H_

#endif  // GIT_OFFLINE_SRC_MEDIA_READER_H_
```

The hook rejects `#pragma once` and skips `build/` and `third_party/`.
