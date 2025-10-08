# Secure Testing with API Keys

## Quick Testing

```bash
# Environment variable (auto-cleanup)
MARTA_API_KEY="your-key-here" ./test_env.sh
```

## What These Scripts Do

1. Temporarily inject your API key into code
2. Build and test the app
3. Automatically remove key when done (Ctrl+C)
4. Keep source code clean for commits

## Security Rules

- ✅ Use testing scripts only
- ✅ Never edit source files directly  
- ✅ Never commit API keys
- ✅ Scripts auto-cleanup on exit

## Safe Workflow

```bash
# 1. Test with key
MARTA_API_KEY="your-key" ./test_env.sh

# 2. Exit (Ctrl+C) - automatic cleanup

# 3. Commit safely (no keys in code)
git add . && git commit -m "your changes"
```

**Note**: Production users enter their own API keys through the watch interface.
