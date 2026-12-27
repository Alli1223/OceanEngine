#!/usr/bin/env bash
# Installs the status page as a systemd service. Run it again to update. Needs: python3, sudo.
set -euo pipefail
cd "$(dirname "$0")"

sudo install -d /usr/local/lib/ocean-status
sudo install -m 644 ocean_status.py index.html /usr/local/lib/ocean-status/
sudo install -m 644 ocean-status.service /etc/systemd/system/ocean-status.service
if [[ ! -e /etc/default/ocean-status ]]; then # keep the settings when updating
    sudo install -m 644 ocean-status.default /etc/default/ocean-status
fi
sudo systemctl daemon-reload
sudo systemctl enable ocean-status
sudo systemctl restart ocean-status
sleep 1
systemctl --no-pager --lines=5 status ocean-status
