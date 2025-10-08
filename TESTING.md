# Secure API Key Testing

This document explains how to test the MARTA Rail Lines app with your API key without compromising security.

## ⚠️ Security First

- **Never commit API keys to the repository**
- **Never hardcode keys in source files**
- **Always use the testing scripts for development**

## 🧪 Testing Methods

### Method 1: Command Line Argument

```bash
./test_with_key.sh your-api-key-here
```

### Method 2: Environment Variable (Recommended)

```bash
export MARTA_API_KEY="your-api-key-here"
./test_env.sh
```

Or as a one-liner:
```bash
MARTA_API_KEY="your-key" ./test_env.sh
```

## 🔄 What the Scripts Do

1. **Temporarily inject** your API key into the code
2. **Build and install** the app with the key
3. **Start logging** to test real API calls
4. **Automatically clean up** when you stop (Ctrl+C)
5. **Restore original code** - safe to commit!

## 🔐 Security Features

- Keys are never saved to disk
- Original code is automatically restored
- `.gitignore` prevents accidental commits
- Environment variables are cleared after use
- Key format validation

## 🎯 Production Use

In production, users will:
1. Get their own free API key from [developer.itsmarta.com](http://developer.itsmarta.com)
2. Enter it through the Pebble app configuration
3. The app stores it securely in Pebble's persistent storage

## 🚫 What NOT to Do

```bash
# ❌ Don't do this - commits your key!
git add .
git commit -m "added my api key"

# ❌ Don't edit the source files directly
# Instead use the test scripts
```

## ✅ Safe Development Workflow

```bash
# 1. Test with your key
MARTA_API_KEY="your-key" ./test_env.sh

# 2. Stop testing (Ctrl+C) - auto-cleanup happens

# 3. Commit your changes (key is gone!)
git add .
git commit -m "implemented new feature"
```
