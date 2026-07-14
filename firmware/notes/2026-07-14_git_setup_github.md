# Git 版本控制配置 + GitHub 远程仓库推送

**日期**：2026-07-14

---

## 背景

项目初始处于无版本控制状态，后续代码改动无法回滚，也无远程备份。需要建立 Git 版本控制并推送到 GitHub 远程仓库。

## 仓库信息

| 项目 | 内容 |
|------|------|
| 远程仓库 | `https://github.com/GoodbyeLina/CDCY-stackchan.git` |
| 默认分支 | `main` |
| Git 数据目录 | VM 内部路径（不在 F: 盘上） |
| 工作目录 | `F:\StackChan-main` |

## 为什么 Git 数据目录不在 F: 盘

F: 盘挂载到 VM 后文件系统权限受限，`git init` 无法在 `F:\StackChan-main` 下正常创建 `.git` 目录。所以 Git 仓库的数据目录放在 VM 内部存储中，工作目录（`--work-tree`）指向 `F:\StackChan-main`。

这意味着：
- 每次打开新会话需要重新连接 Git（路径映射），但历史提交记录不会丢失
- `F:\StackChan-main` 下的代码文件不受影响
- 如果 Git 仓库数据丢失，可以用 `git init --separate-git-dir` 重新连接

## 已做的工作

1. **初始化仓库**：创建 Git 仓库，`main` 分支
2. **首次提交**：提交了全部项目文件（firmware、app、server、remote、root 配置文件），共 673 个文件
3. **配置 `.gitignore`**：`firmware/.gitignore` 已排除 build、components、sdkconfig、xiaozhi-esp32 等编译产物
4. **配置远程仓库**：添加 GitHub remote，设置 credential.helper 存储认证
5. **推送代码**：已成功推送到 `main` 分支

## 新增文件

| 文件 | 说明 |
|------|------|
| `scripts/save_progress.sh` | 一键保存当天代码进度的脚本 |

## 日常保存方式

方式一：手动运行脚本
```bash
bash scripts/save_progress.sh "写你今天的改动内容和描述"
```

方式二：在对话中直接说"帮我保存进度"

执行时会自动：
1. 创建或切换到当天日期分支：`daily/2026-07-14`
2. 添加所有改动并提交
3. 打标签：`snapshot/2026-07-14-1755`（日期+时间）
4. 回到 main 分支

## 回滚到指定版本

```bash
# 方法1：查看所有保存标签
git --git-dir=<git-dir-path> --work-tree=F:\StackChan-main tag -l 'snapshot/*'

# 方法2：回滚到某个版本（创建一个新分支，不改历史）
git --git-dir=<git-dir-path> --work-tree=F:\StackChan-main checkout -b restore_20260714 snapshot/2026-07-14-1755

# 或者直接查看某次改动
git --git-dir=<git-dir-path> --work-tree=F:\StackChan-main log --oneline daily/2026-07-14
```

> 注：`<git-dir-path>` 是 VM 内部的 Git 数据目录路径，在新会话中可能需要先确认。

## Token 认证

已配置 GitHub Personal Access Token 认证：
- Token 存储在本地的 Git credential store 中
- 不影响其他开发者拉取或提交代码
- 只对当前机器的当前用户生效

## 注意事项

- 远程仓库目前只推送了 `main` 分支，`daily/*` 分支和 `snapshot/*` 标签默认不会推送
- 如果需要推送日常分支/标签到远程，使用 `git push origin daily/2026-07-14` 或完整推送 `git push --tags origin main`
- 编译产物（`build/`、`sdkconfig` 等）已被 `.gitignore` 排除，不会上传
