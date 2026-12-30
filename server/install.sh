#!/usr/bin/env bash
# Builds the dedicated server and installs it as a systemd service. Run it again to update.
# The service keeps the name ocean-server from before the game was renamed, and with it the saved world and the settings.
# Needs: g++ 13 or newer, cmake, ninja, git, sudo.
set -euo pipefail
cd "$(dirname "$0")/.."

cmake --preset server
cmake --build --preset server --target ocean_server

sudo install -m 755 build/server/bin/fairwinds_server /usr/local/bin/fairwinds_server
sudo install -m 644 server/ocean-server.service /etc/systemd/system/ocean-server.service
if [[ ! -e /etc/default/ocean-server ]]; then # keep the settings when updating
    sudo install -m 644 server/ocean-server.default /etc/default/ocean-server
fi
sudo systemctl daemon-reload
sudo systemctl enable ocean-server
sudo systemctl restart ocean-server
sleep 2
systemctl --no-pager --lines=10 status ocean-server
