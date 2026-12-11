# Admin Panel Setup

## Quick Start (Mobile-Friendly)

The admin panel lets you trigger scrapes from your phone and see real-time status.

### 1. Generate Secrets

```bash
# Generate a secure random secret
openssl rand -hex 32
# Example output: a1b2c3d4e5f6...
```

### 2. Add Environment Variables

**Local development (`.env.local`):**
```bash
ADMIN_SECRET=your-generated-secret
GITHUB_TOKEN=ghp_your-github-token-with-repo-scope
NEXT_PUBLIC_ADMIN_SECRET=your-generated-secret
```

**Vercel/Netlify/GitHub Pages:**
Add these as environment variables in your platform's dashboard:
- `ADMIN_SECRET` - for server-side API auth
- `GITHUB_TOKEN` - for triggering GitHub Actions (needs `repo` or `workflow` scope)
- `NEXT_PUBLIC_ADMIN_SECRET` - for client-side API calls (same as ADMIN_SECRET)

### 3. GitHub Token Setup

1. Go to GitHub Settings → Developer settings → Personal access tokens → Fine-grained tokens
2. Generate new token with:
   - Repository access: `Composer` repo
   - Permissions: `Actions: Read & Write`, `Contents: Read & Write`
3. Copy token → add as `GITHUB_TOKEN` env var

### 4. Access Admin Panel

**From phone:**
- Visit: `https://rudolfwesterholm.com/admin`
- Or long-press the "🎸 Keikat" title on the keikka page for 800ms

**Features:**
- 📊 Shows current event count, last update, next scheduled run
- 🚀 One-tap "Trigger Scrape Now" button
- ⏳ Real-time workflow status polling (queued → in_progress → completed)
- 🔗 Direct link to GitHub Actions run
- 📱 Fully mobile-responsive

### 5. How It Works

```
Phone tap "Trigger Scrape"
       ↓
POST /api/admin/scrape (with secret)
       ↓
GitHub Actions API: workflow_dispatch
       ↓
GitHub Actions runs fetch-keikka-events.mjs
       ↓
Commits updated keikka/keikka.json
       ↓
Auto-deploys to GitHub Pages
       ↓
Admin panel polls → shows "completed" → refreshes data
```

### 6. Scheduled Runs (Automatic)

GitHub Actions runs automatically at:
- **06:00 EET/EEST** (Finnish morning)
- **19:00 EET/EEST** (Finnish evening)

No manual intervention needed!

### 7. Troubleshooting

**"Unauthorized" error:**
- Check `ADMIN_SECRET` matches in both `.env.local` and Vercel/GitHub Pages env vars
- Ensure `NEXT_PUBLIC_ADMIN_SECRET` is set for client-side calls

**"Failed to trigger workflow":**
- Verify `GITHUB_TOKEN` has `repo` or `workflow` scope
- Check token hasn't expired

**Workflow stuck in "queued":**
- GitHub Actions may have queue delays
- Check Actions tab on GitHub for status

**Admin panel not loading:**
- Run `npm run dev` locally to test
- Check browser console for errors