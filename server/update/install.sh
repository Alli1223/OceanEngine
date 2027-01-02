#!/usr/bin/env bash
# Keeps the installed server up to date with the repository's main branch from now on.
# Run server/install.sh first. Run this again after a change in this directory: the
# updater never updates itself. Needs: g++ 13 or newer, cmake, ninja, git, python3, sudo.
set -euo pipefail
cd "$(dirname "$0")"

id ocean-build &> /dev/null || sudo useradd --system --home-dir /var/lib/ocean-build --shell /usr/sbin/nologin ocean-build
sudo install -d -m 755 -o ocean-build -g ocean-build /var/lib/ocean-build
sudo install -d /usr/local/lib/ocean-update
sudo install -m 755 ocean_update.sh /usr/local/lib/ocean-update/
sudo install -m 644 ocean-update.service ocean-update.timer /etc/systemd/system/
if [[ ! -e /etc/default/ocean-update ]]; then # keep the settings when updating
    sudo install -m 644 ocean-update.default /etc/default/ocean-update
fi
sudo systemctl daemon-reload
sudo systemctl enable ocean-update.timer
sudo systemctl restart ocean-update.timer
systemctl --no-pager list-timers ocean-update.timer
