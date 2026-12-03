"""Frozen setup entry point; installed commands retain their normal dispatcher."""
import sys
from installer.beta_setup_v001 import run_cli
from installer.setup_v1 import main

if __name__ == '__main__':
    args = sys.argv[1:]
    beta_command = not args or args[0] in ('ui', 'find', 'fetch', 'beta-preflight', 'beta-plan', 'beta-install', 'beta-repair', 'beta-verify', 'beta-recover', 'beta-uninstall')
    if args and args[0].startswith('beta-'):
        args[0] = args[0][5:]
    raise SystemExit(run_cli(args) if beta_command else main(args))
