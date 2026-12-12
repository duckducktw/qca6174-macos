#!/bin/bash
# Sync the driver source to acer, push it into the guest, and compile the
# Ventura kext there. The guest must be booted over SSH with the kext disabled
# if the current bundle panics.
set -u
SRC="$HOME/Data/Dev/qca6174-native"
cd "$SRC" || exit 1
tar czf /tmp/qca-src.tgz --exclude=build --exclude=.git --exclude=artifacts-ci* . || exit 1
scp -q /tmp/qca-src.tgz 100.64.0.152:/tmp/ || exit 1
ssh 100.64.0.152 'scp -q -P 2223 -o StrictHostKeyChecking=no /tmp/qca-src.tgz user@127.0.0.1:/tmp/ && ssh -o StrictHostKeyChecking=no -p 2223 user@127.0.0.1 "tar xzf /tmp/qca-src.tgz -C ~/qca && cd ~/qca && make VENTURA=1 -j2 kext 2>&1 | grep -E \"error:|Built\" | tail -10"' 2>&1
