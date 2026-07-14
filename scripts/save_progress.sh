#!/bin/bash
# ============================================================
# StackChan 每日代码保存脚本
# 用法: bash scripts/save_progress.sh "本次改动的简短描述"
# 示例: bash scripts/save_progress.sh "修复触摸延迟，新增PWM舵机驱动"
# ============================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_NAME="stack-chan"
GIT_DIR="/sessions/ecstatic-magical-rubin/.git-repo"
WORK_TREE="$PROJECT_DIR"

# 1. 检查传入的描述参数
if [ -z "$1" ]; then
    echo "❌ 缺少改动描述"
    echo "用法: bash scripts/save_progress.sh \"本次改动的简短描述\""
    exit 1
fi

DESCRIPTION="$1"
DATE_TAG="$(date '+%Y-%m-%d')"
TIME_TAG="$(date '+%H%M')"
BRANCH_NAME="daily/${DATE_TAG}"

# 2. 检查是否有未提交的改动
UNTRACKED=$(GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git status --porcelain 2>/dev/null | wc -l)
if [ "$UNTRACKED" -eq 0 ]; then
    echo "✓ 自上次提交后没有新的改动"
    exit 0
fi

# 3. 显示改动概况
echo "========================================"
echo "📦  $PROJECT_NAME 代码保存"
echo "📅  $DATE_TAG $TIME_TAG"
echo "📝  $DESCRIPTION"
echo "========================================"
echo ""
echo "以下文件有改动："
GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git status --short
echo ""

# 4. 创建或切换到当天的分支
if GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git show-ref --verify --quiet "refs/heads/$BRANCH_NAME"; then
    GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git checkout "$BRANCH_NAME" 2>/dev/null
else
    GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git checkout -b "$BRANCH_NAME" 2>/dev/null || \
    GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git checkout "$BRANCH_NAME" 2>/dev/null
fi

# 5. 添加所有改动并提交
GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git add -A
GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git commit -m "[${DATE_TAG}] ${DESCRIPTION}"

# 6. 打标签（方便快速回滚到某次保存点）
TAG_NAME="snapshot/${DATE_TAG}-${TIME_TAG}"
GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git tag -f "$TAG_NAME"

# 7. 回到 main 分支
GIT_DIR="$GIT_DIR" GIT_WORK_TREE="$WORK_TREE" git checkout main 2>/dev/null

echo ""
echo "✅ 保存成功！"
echo "   分支: $BRANCH_NAME"
echo "   标签: $TAG_NAME"
echo ""
echo "回滚到此版本：git checkout $TAG_NAME"
