#!/usr/bin/env python3
"""Dedicated UDP server for AETHRYN: Breach multiplayer.

The game client only needs this file and the normal build. Run it before
starting clients:

    python3 games/fps/server.py --port 7777

The server is authoritative for health, kills and respawns. Player movement
is client-authoritative: each client sends its position at 20 Hz and the
server fans it out to everyone.
"""

from __future__ import annotations

import argparse
import math
import select
import socket
import sys
import time
from dataclasses import dataclass, field

# x, y, z, yaw. y is the player's centre; feet are at y - 0.9.
SPAWNS = [
    (0.0, -1.0178, 0.0, 0.0),
    (14.0, -1.0178, 14.0, 180.0),
    (-14.0, -1.0178, 14.0, 0.0),
    (14.0, -1.0178, -14.0, 0.0),
    (-14.0, -1.0178, -14.0, 180.0),
    (-2.0, -1.0178, 18.0, 180.0),
    (-2.0, -1.0178, -18.0, 0.0),
    (14.0, -1.0178, -2.0, 180.0),
    (-14.0, -1.0178, -2.0, 0.0),
]


@dataclass
class Player:
    player_id: int
    address: tuple[str, int]
    x: float
    y: float
    z: float
    yaw: float
    health: int = 100
    last_seen: float = field(default_factory=time.monotonic)


class Server:
    def __init__(self, host: str, port: int, max_players: int,
                 max_health: int = 100, decal_life: float = 10.0,
                 quiet: bool = False) -> None:
        self.max_players = max_players
        self.max_health = max(1, max_health)
        self.decal_life = max(0.0, decal_life)
        self.decals: list[tuple[float, float, float, float, float, float, float]] = []
        self.quiet = quiet
        self.next_id = 1
        self.next_spawn = 0
        self.players: dict[tuple[str, int], Player] = {}

        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.setblocking(False)

        self.log(f"listening on {host}:{port} (max {max_players} players)")

    def log(self, message: str) -> None:
        if not self.quiet:
            print(f"[aethryn-server] {message}", flush=True)

    def send(self, address: tuple[str, int], message: str) -> None:
        try:
            self.sock.sendto(message.encode("utf-8"), address)
        except OSError:
            pass

    def broadcast(self, message: str, except_address: tuple[str, int] | None = None) -> None:
        for address in list(self.players):
            if address == except_address:
                continue
            self.send(address, message)

    def spawn_for(self) -> tuple[float, float, float, float]:
        spawn = SPAWNS[self.next_spawn % len(SPAWNS)]
        self.next_spawn += 1
        return spawn

    def find_by_id(self, player_id: int) -> Player | None:
        for player in self.players.values():
            if player.player_id == player_id:
                return player
        return None

    def join(self, address: tuple[str, int]) -> None:
        player = self.players.get(address)
        is_new = False
        if player is None:
            if len(self.players) >= self.max_players:
                self.send(address, "FULL")
                return
            x, y, z, yaw = self.spawn_for()
            player = Player(self.next_id, address, x, y, z, yaw)
            player.health = self.max_health
            is_new = True
            self.next_id += 1
            self.players[address] = player
            self.log(f"player {player.player_id} joined from {address[0]}:{address[1]}")

        # The first WELCOME completes the engine's tiny handshake. JOIN is the
        # game-level message that gives the client its id and spawn.
        self.send(address, "WELCOME")
        self.send(
            address,
            f"JOIN {player.player_id} {player.x:.2f} {player.y:.2f} {player.z:.2f} {player.yaw:.1f} {self.max_health}",
        )
        if is_new:
            now = time.monotonic()
            for decal in self.decals:
                if decal[6] > now:
                    self.send(
                        address,
                        "DECAL " + " ".join(f"{value:.3f}" for value in decal[:6]),
                    )

    def remove(self, address: tuple[str, int], reason: str) -> None:
        player = self.players.pop(address, None)
        if player is not None:
            self.broadcast(f"BYE {player.player_id}")
            self.log(f"player {player.player_id} left ({reason})")

    def handle(self, message: str, address: tuple[str, int]) -> None:
        if not message:
            return

        if message == "HELLO":
            self.join(address)
            return

        player = self.players.get(address)
        if player is None:
            return

        parts = message.split()
        if not parts:
            return
        kind = parts[0]
        player.last_seen = time.monotonic()

        if kind == "STATE" and len(parts) >= 5:
            try:
                player.x = float(parts[1])
                player.y = float(parts[2])
                player.z = float(parts[3])
                player.yaw = float(parts[4])
            except ValueError:
                return
            return

        if kind == "HEAL" and len(parts) >= 2:
            try:
                amount = max(1, min(self.max_health, int(round(float(parts[1])))))
            except ValueError:
                return
            player.health = min(self.max_health, player.health + amount)
            return

        if kind == "DECAL" and len(parts) >= 7:
            try:
                values = [float(parts[i]) for i in range(1, 7)]
            except ValueError:
                return
            if not all(math.isfinite(value) for value in values):
                return
            now = time.monotonic()
            decal = (*values, now + self.decal_life)
            self.decals.append(decal)
            if len(self.decals) > 200:
                self.decals.pop(0)
            self.broadcast(
                "DECAL " + " ".join(f"{value:.3f}" for value in values),
                except_address=address,
            )
            return

        if kind == "HIT" and len(parts) >= 3:
            try:
                target_id = int(float(parts[1]))
                damage = max(0, min(200, int(round(float(parts[2])))))
            except ValueError:
                return
            target = self.find_by_id(target_id)
            if target is None or target is player:
                return
            target.health = max(0, target.health - damage)
            self.broadcast(f"DAMAGE {target.player_id} {damage}")
            if target.health <= 0:
                x, y, z, yaw = self.spawn_for()
                target.health = self.max_health
                target.x, target.y, target.z, target.yaw = x, y, z, yaw
                self.broadcast(f"KILL {player.player_id} {target.player_id}")
                self.broadcast(
                    f"RESPAWN {target.player_id} {x:.2f} {y:.2f} {z:.2f} {yaw:.1f}"
                )
                self.log(f"player {player.player_id} eliminated player {target.player_id}")
            return

        if kind == "BYE":
            self.remove(address, "client said bye")

    def snapshot(self) -> None:
        now = time.monotonic()
        self.decals = [decal for decal in self.decals if decal[6] > now]
        parts = ["SNAP", str(len(self.players))]
        for player in sorted(self.players.values(), key=lambda p: p.player_id):
            parts.extend(
                [
                    str(player.player_id),
                    f"{player.x:.2f}",
                    f"{player.y:.2f}",
                    f"{player.z:.2f}",
                    f"{player.yaw:.1f}",
                    str(player.health),
                ]
            )
        self.broadcast(" ".join(parts))

    def run(self) -> None:
        last_snapshot = 0.0
        last_timeout = 0.0
        while True:
            now = time.monotonic()
            readable, _, _ = select.select([self.sock], [], [], 0.01)
            if readable:
                while True:
                    try:
                        data, address = self.sock.recvfrom(2048)
                    except BlockingIOError:
                        break
                    except OSError:
                        break
                    try:
                        message = data.decode("utf-8", errors="ignore").strip()
                    except Exception:
                        continue
                    self.handle(message, address)

            now = time.monotonic()
            if now - last_snapshot >= 0.05:
                self.snapshot()
                last_snapshot = now

            if now - last_timeout >= 1.0:
                last_timeout = now
                for address, player in list(self.players.items()):
                    if now - player.last_seen > 10.0:
                        self.remove(address, "timeout")


def main() -> int:
    parser = argparse.ArgumentParser(description="Dedicated AETHRYN: Breach server")
    parser.add_argument("--host", default="0.0.0.0", help="bind address (default 0.0.0.0)")
    parser.add_argument("--port", type=int, default=7777, help="UDP port (default 7777)")
    parser.add_argument("--max-players", type=int, default=16, help="player limit (default 16)")
    parser.add_argument("--max-health", type=int, default=100, help="player health (default 100)")
    parser.add_argument("--decal-life", type=float, default=10.0, help="bullet mark lifetime (default 10)")
    parser.add_argument("--quiet", action="store_true", help="disable connection logs")
    args = parser.parse_args()

    server = Server(
        args.host,
        args.port,
        max(2, args.max_players),
        max(1, args.max_health),
        max(0.0, args.decal_life),
        args.quiet,
    )
    try:
        server.run()
    except KeyboardInterrupt:
        print("\n[aethryn-server] stopped", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
