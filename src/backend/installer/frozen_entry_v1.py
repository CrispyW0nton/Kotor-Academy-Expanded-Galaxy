"""PyInstaller entry point. All commands share the same application and lease."""
from installer.setup_v1 import main

if __name__ == '__main__':
    raise SystemExit(main())
