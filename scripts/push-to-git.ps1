param(
    [string]$Message = "chore: update SANGEET queue project"
)

$ErrorActionPreference = "Stop"

Write-Host "==> git status" -ForegroundColor Cyan
git status --short

$changes = git status --porcelain
if (-not $changes) {
    Write-Host "Nothing to commit; working tree is clean." -ForegroundColor Yellow
} else {
    git add -A
    git commit -m $Message
}

$remote = git remote get-url origin 2>$null
if (-not $remote) {
    Write-Host ""
    Write-Host "No 'origin' remote is configured yet." -ForegroundColor Yellow
    Write-Host "Create a repo named 'sangeet' on GitHub, then run:"
    Write-Host "  git remote add origin https://github.com/<your-username>/sangeet.git"
    Write-Host "  git push -u origin main"
    exit 0
}

$branch = (git rev-parse --abbrev-ref HEAD).Trim()
Write-Host "==> Pushing $branch to $remote" -ForegroundColor Cyan
git push -u origin $branch
