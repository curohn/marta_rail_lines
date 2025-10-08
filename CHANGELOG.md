# Changelog

## Repository Cleanup (2025-10-08)

### Removed
- `.env` - Contained sensitive API key
- `CLAUDE.md` - Development notes (not needed in repo)
- `pebble_screenshot_*.png` - Screenshots (cluttering repo)
- `test_with_key.sh` - Simplified to single testing script
- `resources/` directory - Unused logo files
- `.cursor/` directory - IDE-specific files

### Simplified
- `README.md` - Reduced from 217 to 58 lines, focused on essentials
- `TESTING.md` - Reduced from 77 to 26 lines, single testing method
- `.gitignore` - Streamlined security rules
- `.env.example` - Minimalist template

### Result
- **Cleaner repository** with only essential files
- **Better security** with no API keys in history  
- **Simpler documentation** focusing on key information
- **Single testing workflow** using environment variables

Files remaining: 18 (down from 25+)
