#!/bin/bash

# MARTA API Testing Script
# Usage: ./test_with_key.sh [your-api-key]
# 
# This script allows you to test the app with your API key without
# committing it to the repository. The key is temporarily injected
# into the build for testing purposes only.

set -e

API_KEY="$1"

if [ -z "$API_KEY" ]; then
    echo "Usage: $0 <your-marta-api-key>"
    echo ""
    echo "This script temporarily injects your API key for testing."
    echo "The key is NOT saved to any files or committed to git."
    echo ""
    echo "Example:"
    echo "  $0 d561a89d-a8ed-4ede-b852-b17f75d35ffd"
    exit 1
fi

echo "🔑 Testing with API key: ${API_KEY:0:8}..."
echo "📝 Creating temporary test configuration..."

# Create a temporary backup of network.c
cp src/c/network.c src/c/network.c.backup

# Temporarily inject the API key for testing
sed -i.tmp "s/s_api_key\[0\] = '\\\\0';/strncpy(s_api_key, \"$API_KEY\", sizeof(s_api_key) - 1); s_api_key[sizeof(s_api_key) - 1] = '\\\\0';/" src/c/network.c

echo "🔨 Building app with test configuration..."
pebble build

echo "📱 Installing to basalt emulator..."
pebble install --emulator basalt

echo "🚀 Starting logs (press Ctrl+C to stop)..."
echo "   Your API key is active for this session only."
echo "   The key will be automatically removed when you stop the logs."
echo ""

# Function to cleanup on exit
cleanup() {
    echo ""
    echo "🧹 Cleaning up test configuration..."
    mv src/c/network.c.backup src/c/network.c
    rm -f src/c/network.c.tmp
    echo "✅ API key removed from code. Safe to commit!"
    exit 0
}

# Set trap to cleanup on script exit
trap cleanup EXIT INT TERM

# Start the logs
pebble logs --emulator basalt
