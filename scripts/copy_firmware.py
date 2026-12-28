Import("env")
import os
import shutil

def copy_firmware(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    project_dir = env.subst("$PROJECT_DIR")
    firmware = os.path.join(build_dir, "firmware.bin")
    if os.path.isfile(firmware):
        out_dir = os.path.join(project_dir, "release")
        os.makedirs(out_dir, exist_ok=True)
        shutil.copy2(firmware, os.path.join(out_dir, "Acquirer-FunOS-firmware.bin"))

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", copy_firmware)
