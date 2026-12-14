# qBittorrent 5.3.1 diagnostic build

This branch (`diag-5.3.1`) is the official `release-5.3.1` source plus diagnostic logging. It exists to find out why qBittorrent stops working after the VPN adapter it is bound to is recreated (for example when Proton VPN reconnects to another server): it keeps listening, but DHT stays at 0 nodes, no peers connect, and a normal exit hangs. Related upstream reports: qbittorrent/qBittorrent#21288, qbittorrent/qBittorrent#23500, arvidn/libtorrent#4412.

The version is unchanged, so peers and trackers see the same client as the official 5.3.1 (`-qB5310-`, `qBittorrent/5.3.1`). It is meant to run as a separate instance with its own profile and public torrents only, not in place of a normal installation.

## What it adds

`src/base/bittorrent/diaglog.cpp` writes to `<profile data folder>/diag/libtorrent.log`, rotated at 64 MiB with 8 files kept:

- libtorrent alerts that qBittorrent normally does not request or log: session log, DHT log (each DHT packet as direction, node and size), connection attempts, port mapping log, tracker replies and errors, and every error alert (including UDP socket errors).
- A line of session counters every 10 seconds: DHT nodes, DHT messages in/out/dropped, UDP receive events, peer connection attempts and failures, uTP packets.
- A main-thread heartbeat every 30 seconds with the time since libtorrent last answered a stats request, to tell a hung network thread from a hung main thread.
- A flushed line for each shutdown step, so the last line shows where a hanging exit stopped.

## Build

`.github/workflows/ci_windows.yaml` builds one Windows x64 configuration with libtorrent 2.1.3 (the version the official 5.3.1 release uses) and uploads a portable folder with `qbittorrent.pdb`. It does not build an installer, so it cannot be installed over a normal qBittorrent by accident. The other workflows are removed from this branch.
