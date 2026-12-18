"""Linux offscreen terminal QA. Run from source root with graphical build directory."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def synthetic_catalog(root):
    # Placeholder stats and idle motion only. No maps, meshes, audio or disc data.
    for slot in 'core booster head arms blade hand back generator fcs legs'.split():
        folder=root/'parts'/slot
        folder.mkdir(exist_ok=True,parents=True)
        for i in [0,1,2,3,5,40]:
            (folder/f'{i:03}-fixture.toml').write_text(f'''name = "SYNTH-{slot}-{i}"
game_index = {i}
weight = 100
energy_drain = 10
price = 1000
ap = 2000
carry_limit = 5000
arm_load_limit = 5000
output = 5000
capacity = 28000
attack = {100 if slot=='hand' else 0}
ammo = 200
    ''')
    (root/'motion').mkdir(exist_ok=True)
    (root/'motion/models.toml').write_text('[[model]]\nid = 0\ncore = 0\narms = [0, 1]\nlegs = [0, 3]\n')
    (root/'motion/model-00.toml').write_text('[[anim]]\nindex = 0\nlength = 1\nkeys = [[0,0,0,0]]\n')


def run(build, tmp):
    fixture = "data/campaigns/game4/fixture-sponsor.g4"
    catalog = tmp / "catalog"
    synthetic_catalog(catalog)
    env = dict(os.environ, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy",
               LIBGL_ALWAYS_SOFTWARE="1")
    # Both handoffs come from the native combat runner, in a disposable directory.
    subprocess.run([build / "test_gen1_career", fixture], check=True,
                   env=dict(env, G4_TEST_EXPORT_QUALIFIED=str(tmp / "qualified"),
                            G4_TEST_EXPORT_AWARDED=str(tmp / "awarded")))
    for name, keys, expected in [
        ("qualified", "wait,info,extra,ok,ok", ["agreement fixture.retainer status=1"]),
        ("awarded", "wait,lb,right,right,right,down,down,ok,ok,back,info,extra,ok,ok",
         ["agreement fixture.retainer status=2 fulfilled=1",
          "manufacturer=fixture.commercial available=0 owned=1",
          "equipment fixture.test_weapon family=fixture.trial fitted=1",
          "fixture.trial_award fixture.commercial fixture.test_weapon 0 -> 1"]),
    ]:
        home = tmp / (name + "-home")
        profile = home / "ACR-Expanded/Armored-CoreR-Expanded/game4-fixture-v7.g4save"
        profile.parent.mkdir(parents=True)
        profile.write_bytes((tmp / name).read_bytes())
        with subprocess.Popen([build / "armored-corer", catalog, "--game4"],
                              env=dict(env, HOME=str(home), XDG_DATA_HOME=str(home),
                                       XDG_CONFIG_HOME=str(home), ACR_KEYS=keys)) as game:
            try:
                deadline = time.monotonic() + 30
                while time.monotonic() < deadline and game.poll() is None:
                    time.sleep(0.25)
                    result = subprocess.run([build / "acr-game4-inspect", fixture, profile],
                                            capture_output=True, text=True)
                    if not result.returncode and all(x in result.stdout for x in expected):
                        print(name, keys, result.stdout, flush=True)
                        break
                else:
                    raise RuntimeError(f"{name} did not persist the expected terminal actions")
            finally:
                # The menu waits indefinitely for input. Stop after reading the durable save.
                game.terminate()
                try:
                    game.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    game.kill()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        run(Path(sys.argv[1]).resolve(), Path(directory))
