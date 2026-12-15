#!/usr/bin/env python3
"""Android packaging flow for the future native/interpreter product."""

from __future__ import annotations

import argparse
import base64
import binascii
import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

from tools.launcher import runtime_blocker
from tools.paths import BESIDE, setup_ui_dir
from tools.product_version import read_version, version_code
from tools.release_common import refuse

ROOT = Path(__file__).resolve().parents[1]

BUILD = ROOT / "build" / "android"
ABI = "arm64-v8a"
MIN_API = 21
BUILD_TOOLS = "35.0.0"
# Public signer of the already published v0.1.0 APK; updates must retain it.
PUBLISHED_CERT_SHA256 = "DE34DE30538BE4197BC56196F9999D20BBFA11A8E15832D6B44D02BDBF730BF1"


def run(command: list[str], *, cwd: Path = ROOT, environment: dict[str, str] | None = None) -> None:
    print("android:", " ".join(command))
    subprocess.run(command, cwd=cwd, env=environment, check=True)


def resolve_lucent_dir() -> Path:
    value = os.environ.get("BENEFACTOR_LUCENT_DIR")
    if value:
        candidate = Path(value).expanduser().resolve()
        if not candidate.is_dir():
            refuse("android", f"BENEFACTOR_LUCENT_DIR is not a directory: {candidate}")
        return candidate
    candidate = (BESIDE / "lucent").resolve()
    if candidate.is_dir():
        return candidate
    refuse("android", "BENEFACTOR_LUCENT_DIR must name its source checkout")


def android_sdk() -> Path:
    for variable in ("ANDROID_SDK_ROOT", "ANDROID_HOME"):
        value = os.environ.get(variable)
        if value and Path(value).is_dir():
            return Path(value).resolve()
    refuse("android", "set ANDROID_SDK_ROOT to a complete Android SDK")


def android_ndk(sdk: Path) -> Path:
    expected = sdk / "ndk" / "28.2.13676358"
    if not expected.is_dir():
        refuse("android", f"Android NDK 28.2.13676358 is missing: {expected}")
    return expected


def shared_android_port_tool():
    configured = os.environ.get("BENEFACTOR_ANDROID_PORT_DIR")
    candidates = (
        [Path(configured).expanduser()] if configured else [BESIDE / "shared" / "android-port"]
    )
    for candidate in candidates:
        tool = candidate.resolve() / "tools" / "android_port.py"
        if not tool.is_file():
            continue
        specification = importlib.util.spec_from_file_location("benefactor_android_port", tool)
        if specification is None or specification.loader is None:
            break
        module = importlib.util.module_from_spec(specification)
        sys.modules[specification.name] = module
        specification.loader.exec_module(module)
        return module
    refuse(
        "android",
        "cannot find shared Android packaging tool; tried: "
        + ", ".join(str(path) for path in candidates),
    )


def required_jdk() -> Path:
    if "BENEFACTOR_JAVA_HOME" in os.environ and "JAVA_HOME" not in os.environ:
        os.environ["JAVA_HOME"] = os.environ["BENEFACTOR_JAVA_HOME"]
    return shared_android_port_tool().select_java_home(minimum=17, maximum=26)


def configure_native(ndk: Path, profile, lucent: Path) -> Path:
    native = BUILD / "native"
    toolchain = ndk / "build/cmake/android.toolchain.cmake"
    run(
        [
            "cmake",
            "-S",
            str(ROOT),
            "-B",
            str(native),
            "-G",
            "Ninja",
            f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
            f"-DANDROID_ABI={ABI}",
            f"-DANDROID_PLATFORM=android-{MIN_API}",
            "-DANDROID_STL=c++_shared",
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DBENEFACTOR_SDL3_PREFIX={profile.prefix}",
            f"-DBENEFACTOR_LUCENT_DIR={lucent}",
            f"-DBENEFACTOR_SETUP_UI_DIR={setup_ui_dir()}",
            # The Android toolchain confines package discovery to the
            # sysroot; the shared dependency prefix (SDL3, FreeType) is a
            # legitimate additional root for this product.
            f"-DCMAKE_FIND_ROOT_PATH={profile.prefix}",
            "-DVulkan_FOUND=FALSE",
        ]
    )
    run(["cmake", "--build", str(native), "--target", "benefactor_product", "--parallel"])
    library = native / "libmain.so"
    if not library.is_file():
        refuse("android", f"native build did not produce {library}")
    return library


def copy_required(source: Path, destination: Path) -> None:
    if not source.is_file():
        refuse("android", f"required build output is missing: {source}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)


def stage_gradle_project(profile) -> Path:
    project = BUILD / "project"
    if project.exists():
        shutil.rmtree(project)
    project.mkdir(parents=True)
    copy_required(ROOT / "platforms/android/build.gradle", project / "build.gradle")
    copy_required(ROOT / "platforms/android/settings.gradle", project / "settings.gradle")
    copy_required(
        ROOT / "platforms/android/gradle-wrapper.properties",
        project / "gradle/wrapper/gradle-wrapper.properties",
    )
    shutil.copytree(ROOT / "platforms/android/app", project / "app")
    android_port = shared_android_port_tool()
    android_port.stage_gradle_runtime(profile.prefix, project)
    return project


def prepare_signing_environment(environment: dict[str, str], jdk: Path) -> Path | None:
    signing_names = (
        "BENEFACTOR_ANDROID_KEYSTORE",
        "BENEFACTOR_ANDROID_KEY_ALIAS",
        "BENEFACTOR_ANDROID_STORE_PASSWORD",
        "BENEFACTOR_ANDROID_KEY_PASSWORD",
    )
    encoded_keystore = environment.pop("BENEFACTOR_ANDROID_KEYSTORE_B64", "")
    if encoded_keystore:
        if environment.get("BENEFACTOR_ANDROID_KEYSTORE"):
            refuse("android", "provide either a keystore path or base64 keystore, not both")
        if environment.get("BENEFACTOR_ANDROID_EPHEMERAL_SIGNING") == "1":
            refuse("android", "persistent and ephemeral signing cannot be selected together")
        if not all(environment.get(name) for name in signing_names[1:]):
            refuse("android", "base64 keystore requires alias, store password, and key password")
        try:
            decoded = base64.b64decode(encoded_keystore, validate=True)
        except binascii.Error:
            refuse("android", "BENEFACTOR_ANDROID_KEYSTORE_B64 is not valid base64")
        if not decoded:
            refuse("android", "BENEFACTOR_ANDROID_KEYSTORE_B64 decoded to an empty keystore")
        keystore = BUILD / "release.keystore"
        keystore.parent.mkdir(parents=True, exist_ok=True)
        keystore.write_bytes(decoded)
        keystore.chmod(0o600)
        environment["BENEFACTOR_ANDROID_KEYSTORE"] = str(keystore)
        return keystore
    configured = [environment.get(name) for name in signing_names]
    if all(configured):
        if environment.get("BENEFACTOR_ANDROID_EPHEMERAL_SIGNING") == "1":
            refuse("android", "persistent and ephemeral signing cannot be selected together")
        return None
    if any(configured):
        refuse(
            "android", "all BENEFACTOR_ANDROID_KEY_* and password variables are required together"
        )
    if environment.get("BENEFACTOR_ANDROID_EPHEMERAL_SIGNING") != "1":
        refuse(
            "android",
            "release APK assembly needs maintainer signing variables or explicit "
            "BENEFACTOR_ANDROID_EPHEMERAL_SIGNING=1",
        )

    keytool = jdk / "bin" / "keytool"
    if not keytool.is_file():
        refuse("android", f"JDK keytool is missing: {keytool}")
    keystore = BUILD / "ci-test.keystore"
    password = "benefactor-ci-only"
    if not keystore.is_file():
        print("android: generating CI-only keystore")
        subprocess.run(
            [
                str(keytool),
                "-genkeypair",
                "-noprompt",
                "-keystore",
                str(keystore),
                "-storepass",
                password,
                "-keypass",
                password,
                "-alias",
                "benefactor-ci",
                "-keyalg",
                "RSA",
                "-keysize",
                "2048",
                "-validity",
                "1",
                "-dname",
                "CN=Benefactor CI",
            ],
            cwd=ROOT,
            env=environment,
            check=True,
        )
    environment.update(
        {
            "BENEFACTOR_ANDROID_KEYSTORE": str(keystore),
            "BENEFACTOR_ANDROID_KEY_ALIAS": "benefactor-ci",
            "BENEFACTOR_ANDROID_STORE_PASSWORD": password,
            "BENEFACTOR_ANDROID_KEY_PASSWORD": password,
        }
    )
    return keystore


def inspect_apk(apk: Path, sdk: Path, *, release: bool, ephemeral_signing: bool) -> None:
    if not apk.is_file():
        refuse("android", f"Gradle did not produce {apk}")
    names = shared_android_port_tool().inspect_apk_runtime(apk, ABI)
    forbidden = [name for name in names if Path(name).name.lower().startswith("disk.")]
    required = {
        f"lib/{ABI}/libmain.so",
        f"lib/{ABI}/libSDL3.so",
        f"lib/{ABI}/libc++_shared.so",
        "resources.arsc",
    }
    missing = sorted(required.difference(names))
    if forbidden:
        refuse("android", "APK contains prohibited disk image paths: " + ", ".join(forbidden))
    if missing:
        refuse("android", "APK is missing required contents: " + ", ".join(missing))
    if release:
        fingerprint = shared_android_port_tool().verify_apk_signature(
            apk, sdk, BUILD_TOOLS, MIN_API
        )
        if not ephemeral_signing and fingerprint != PUBLISHED_CERT_SHA256:
            refuse(
                "android",
                "release APK signer differs from the published Benefactor signing identity: "
                + fingerprint,
            )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--release", action="store_true", help="assemble a signing-required release APK"
    )
    args = parser.parse_args()
    blocker = runtime_blocker()
    if blocker:
        refuse("android", f"Benefactor gameplay product unavailable: {blocker}")
    sdk = android_sdk()
    ndk = android_ndk(sdk)
    jdk = required_jdk()
    lucent = resolve_lucent_dir()
    android_port = shared_android_port_tool()
    profile = android_port.load_android_port_profile(
        ROOT / "platforms/android/android-port-profile.json"
    )
    if profile.abi != ABI or profile.api != MIN_API:
        refuse(
            "android",
            "Android profile must target "
            f"{ABI}/android-{MIN_API}, found {profile.abi}/android-{profile.api}",
        )
    android_port.build_native_dependencies(
        android_port.native_dependency_request_for_profile(profile, ndk),
        max(1, min(os.cpu_count() or 1, 4)),
    )
    native = configure_native(ndk, profile, lucent)
    if native != profile.native_library:
        refuse(
            "android",
            "Android profile package.nativeLibrary must point at the configured native build: "
            f"{native}",
        )
    project = stage_gradle_project(profile)
    android_port.stage_package_runtime(profile)
    environment = dict(os.environ)
    environment["ANDROID_SDK_ROOT"] = str(sdk)
    environment["JAVA_HOME"] = str(jdk)
    # The packager derives both from version.txt itself; passing them here keeps
    # a caller's explicit override authoritative and the two in step.
    version = read_version()
    environment.setdefault("BENEFACTOR_ANDROID_VERSION_NAME", version)
    environment.setdefault("BENEFACTOR_ANDROID_VERSION_CODE", str(version_code(version)))
    temporary_keystore = prepare_signing_environment(environment, jdk)
    try:
        task = ":app:assembleRelease" if args.release else ":app:assembleDebug"
        run(["./gradlew", "--no-daemon", task], cwd=project, environment=environment)
        variant = "release" if args.release else "debug"
        apk = project / f"app/build/outputs/apk/{variant}/app-{variant}.apk"
        inspect_apk(
            apk,
            sdk,
            release=args.release,
            ephemeral_signing=environment.get("BENEFACTOR_ANDROID_EPHEMERAL_SIGNING") == "1",
        )
        output = BUILD / f"Benefactor-{ABI}-{variant}.apk"
        copy_required(apk, output)
    finally:
        if temporary_keystore is not None:
            temporary_keystore.unlink(missing_ok=True)
    print(f"android: wrote {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
