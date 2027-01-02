#!/usr/bin/env bash
# Installs the status page and its controls as systemd services. Run it again to update. Needs: python3, sudo.
set -euo pipefail
cd "$(dirname "$0")"

sudo install -d /usr/local/lib/ocean-status
sudo install -m 644 ocean_status.py index.html /usr/local/lib/ocean-status/
sudo install -d /usr/local/lib/ocean-control
sudo install -m 644 ocean_control.py /usr/local/lib/ocean-control/
if ! sudo test -e /etc/ocean-status.password; then # only root can read it
    python3 -c 'import secrets; print(secrets.token_urlsafe(12))' | sudo install -m 600 /dev/stdin /etc/ocean-status.password
fi
sudo install -m 644 ocean-control.service ocean-control.path /etc/systemd/system/
sudo install -m 644 ocean-status.service /etc/systemd/system/ocean-status.service
if [[ ! -e /etc/default/ocean-status ]]; then # keep the settings when updating
    sudo install -m 644 ocean-status.default /etc/default/ocean-status
fi
sudo systemctl daemon-reload
sudo systemctl enable ocean-status ocean-control.path
sudo systemctl restart ocean-status ocean-control.path
sleep 1
systemctl --no-pager --lines=5 status ocean-status
echo "The password for the controls: sudo cat /etc/ocean-status.password"
