# Pebble MARTA

A GPS-powered Pebble smartwatch app providing real-time MARTA train arrival information for Atlanta transit users.

> **Note**: This application was developed with GitHub Copilot assistance.

## Features

- **GPS Auto-Detection** - Automatically finds your nearest MARTA station
- **Real-time Arrivals** - Live train times via MARTA's official API
- **All Pebble Models** - Works on Classic, Time, Time Round, 2, Time 2
- **Secure API Keys** - Easy on-watch setup, no hardcoded keys

## Quick Start

1. Install app on your Pebble watch
2. Get free API key from [developer.itsmarta.com](http://developer.itsmarta.com/)
3. Long press SELECT in app to enter your API key
4. Done! GPS will auto-detect your nearest station

## Controls

- **UP/DOWN** - Navigate stations
- **SELECT** - Refresh arrivals  
- **LONG SELECT** - Settings (API key entry)

## Development

### Build & Run
```bash
pebble build
pebble install --emulator basalt
pebble logs --emulator basalt
```

### Secure Testing
```bash
# Test with your API key (auto-cleanup)
MARTA_API_KEY="your-key-here" ./test_env.sh
```

### Project Structure
```
src/c/              # Core C application
├── marta_rail_lines.c  # Main app logic & GPS
├── network.c           # API communication  
├── marta_data.c        # Station database
└── settings.c          # API key configuration

src/pkjs/           # JavaScript HTTP/GPS bridge
test_env.sh         # Secure testing script
```

## Security

- ✅ No API keys in source code
- ✅ Local storage only (Pebble persistent storage)
- ✅ Secure testing scripts with auto-cleanup
- ✅ No user tracking or data collection

See `TESTING.md` for secure development workflow.

## Troubleshooting

- **No GPS**: Enable location services on phone
- **No arrivals**: Check API key in settings (long press SELECT)
- **Invalid key**: Use 36-character UUID format

---

Built for Atlanta transit riders 🚇
