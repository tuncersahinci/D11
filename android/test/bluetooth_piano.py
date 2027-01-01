# /// script
# requires-python = ">=3.10"
# dependencies = ["bumble", "grpcio", "protobuf"]
# ///
"""A Bluetooth MIDI piano for the Android emulator: uv run test/bluetooth_piano.py [name] [address] [--pair]

Runs beside the emulator. Lines on stdin are MIDI messages in hex ("90 3c 64"); "drop" hangs up, "quit" ends."""
import asyncio, sys, time
from bumble.core import AdvertisingData, UUID
from bumble.device import Device
from bumble.gatt import Characteristic, CharacteristicValue, Service
from bumble.hci import Address
from bumble.pairing import PairingConfig, PairingDelegate
from bumble.transport import open_transport

MIDI = UUID("03B80E5A-EDE8-4B33-A751-6CE34EC4C700")
PAIR = "--pair" in sys.argv
args = [a for a in sys.argv[1:] if a != "--pair"]
name, address = (args + ["Test Piano", "F0:F1:F2:F3:F4:F5"][len(args):])[:2]

def say(*a): print(*a, flush=True)

async def main():
    async with await open_transport("android-netsim") as link:
        d = Device.with_hci(name, Address(address), link.source, link.sink)
        need = Characteristic.READ_REQUIRES_ENCRYPTION | Characteristic.WRITE_REQUIRES_ENCRYPTION if PAIR else 0
        io = Characteristic("7772E5DB-3868-4112-A1A9-F2669D106BF3",
            Characteristic.Properties.READ | Characteristic.Properties.WRITE_WITHOUT_RESPONSE | Characteristic.Properties.NOTIFY,
            Characteristic.READABLE | Characteristic.WRITEABLE | need, CharacteristicValue(read=lambda c: b"", write=lambda c, v: say("got", v.hex())))
        d.add_services([Service(MIDI, [io])])
        d.advertising_data = bytes(AdvertisingData([(AdvertisingData.FLAGS, b"\x06"), (AdvertisingData.COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS, bytes(MIDI))]))
        d.scan_response_data = bytes(AdvertisingData([(AdvertisingData.COMPLETE_LOCAL_NAME, name.encode())]))
        keys = PairingDelegate.KeyDistribution.DISTRIBUTE_ENCRYPTION_KEY      # no identity key: a controller ignores a plain address once it knows one
        d.pairing_config_factory = lambda c: PairingConfig(delegate=PairingDelegate(local_initiator_key_distribution=keys, local_responder_key_distribution=keys))
        link_to = None
        def joined(c):
            nonlocal link_to
            link_to = c
            say("connected")
            c.on("disconnection", lambda r: say("disconnected"))
            c.on("connection_parameters_update", lambda: say("interval", c.parameters))
        d.on("connection", joined)
        io.on("subscription", lambda c, notify, indicate: say("listening", notify))
        await d.power_on()
        await d.start_advertising(auto_restart=True)
        say("advertising")
        while line := (await asyncio.to_thread(sys.stdin.readline)).strip():
            if line == "quit": break
            if line == "drop": await link_to.disconnect(); continue
            t = int(time.time() * 1000) & 0x1FFF
            b = bytes.fromhex(line)
            packet = bytes([0x80 | t >> 7]) + b"".join(bytes([0x80 | t & 0x7F]) + b[i:i + 3] for i in range(0, len(b), 3))
            await d.notify_subscribers(io, packet)

asyncio.run(main())
