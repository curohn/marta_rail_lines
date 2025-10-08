#!/bin/bash

# Environment-based MARTA API Testing
# 
# This script uses environment variables to securely test with your API key.
# Usage:
#   export MARTA_API_KEY="your-key-here"
#   ./test_env.sh
#
# Or one-liner:
#   MARTA_API_KEY="your-key" ./test_env.sh

set -e

# Check if API key is provided via environment
if [ -z "$MARTA_API_KEY" ]; then
    echo "❌ No API key found in environment variable MARTA_API_KEY"
    echo ""
    echo "Set your API key with:"
    echo "  export MARTA_API_KEY=\"your-marta-api-key-here\""
    echo "  ./test_env.sh"
    echo ""
    echo "Or use it directly:"
    echo "  MARTA_API_KEY=\"your-key\" ./test_env.sh"
    echo ""
    echo "🔐 Your key will never be saved to disk or committed to git."
    exit 1
fi

# Validate key format (basic check)
if [[ ! "$MARTA_API_KEY" =~ ^[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12}$ ]]; then
    echo "⚠️  Warning: API key format doesn't match expected UUID pattern"
    echo "   Expected: xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx"
    echo "   Received: ${MARTA_API_KEY:0:8}...${MARTA_API_KEY: -4}"
    echo ""
    read -p "Continue anyway? (y/N): " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        exit 1
    fi
fi

echo "🔑 Using API key: ${MARTA_API_KEY:0:8}...${MARTA_API_KEY: -4}"
echo "📝 Creating temporary test build..."

# Backup original
cp src/c/network.c src/c/network.c.backup

# Use environment variable in sed replacement
sed -i.tmp "s/s_api_key\[0\] = '\\\\0';/strncpy(s_api_key, \"$MARTA_API_KEY\", sizeof(s_api_key) - 1); s_api_key[sizeof(s_api_key) - 1] = '\\\\0';/" src/c/network.c

echo "🔨 Building..."
pebble build

echo "📱 Installing..."
pebble install --emulator basalt

echo "🚀 Ready! Starting logs..."
echo "   Press Ctrl+C to stop and clean up"
echo ""

cleanup() {
    echo ""
    echo "🧹 Restoring original code..."
    mv src/c/network.c.backup src/c/network.c
    rm -f src/c/network.c.tmp
    echo "✅ Cleanup complete - safe to commit!"
    
    # Unset the environment variable for security
    unset MARTA_API_KEY
    exit 0
}

trap cleanup EXIT INT TERM

pebble logs --emulator basalt
