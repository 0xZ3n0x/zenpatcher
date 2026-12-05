# third_party

Code from other projects, kept as git submodules pinned to one commit and never
edited. After cloning, fetch it with `git submodule update --init`.

| Folder | What | Upstream | Pinned | Licence |
|---|---|---|---|---|
| `yxml` | Small, non-allocating streaming XML parser by Yoran Heling, reads the patch files (`src/core/patches/patch_file.cpp`) | https://code.blicky.net/yorhel/yxml | `6650790` (2020-11-08) | MIT, `yxml/COPYING` |
| `googletest` | GoogleTest, the framework of the host tests in `test/`; not part of the payload | https://github.com/google/googletest | `063de7e` (v1.18.0, 2026-08-10) | BSD-3-Clause, `googletest/LICENSE` |
| `jsmn` | Small JSON tokenizer, reads a PS5 game's `param.json` (`src/core/titles/app_params.cpp`) | https://github.com/zserge/jsmn | `25647e6` (2021-10-14) | MIT, `jsmn/LICENSE` |

Of yxml and jsmn only `yxml/yxml.c`, `yxml/yxml.h` and `jsmn/jsmn.h` are used. `yxml.c` is
generated upstream from `yxml.c.in` and is committed there.

To update one, check out the new commit inside its folder, then commit the
changed folder in this repository and change the commit in the table above:

```bash
git -C third_party/yxml fetch
git -C third_party/yxml checkout <commit>
git add third_party/yxml
```
