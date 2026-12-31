#!/usr/bin/env python3
"""MJQEngine SDK packager and isolated verification script (ADR-0013).

Uses only the Python 3.11+ standard library.

Exit codes:
  0 = All requested steps succeeded
  1 = Packaging or verification failed
  2 = Invalid arguments, config conflict, or missing environment/artifacts
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.parse
import zipfile
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

VALID_CONFIGS = ("Debug", "Release", "RelWithDebInfo")
VARIANT_PRESETS = {
    "static": "windows-msvc",
    "shared": "windows-msvc-shared",
}
STATIC_MODULE_NAMES = (
    "MJQCore",
    "MJQPlatform",
    "MJQRHI",
    "MJQDebug",
    "MJQResource",
    "MJQScene",
    "MJQRenderer",
    "MJQRuntime",
)

FENCE_RE = re.compile(r"^\s*(`{3,}|~{3,})")
INLINE_CODE_RE = re.compile(r"(`+)([^`]|(?<!`)\1(?!`))*?\1")
INLINE_LINK_RE = re.compile(r"!?\[[^\]]*\]\(([^)]+)\)")

APACHE_2_0_TEXT = """Apache License
                           Version 2.0, January 2004
                        http://www.apache.org/licenses/

   TERMS AND CONDITIONS FOR USE, REPRODUCTION, AND DISTRIBUTION

   1. Definitions.

      "License" shall mean the terms and conditions for use, reproduction,
      and distribution as defined by Sections 1 through 9 of this document.

      "Licensor" shall mean the copyright owner or entity authorized by
      the copyright owner that is granting the License.

      "Legal Entity" shall mean the union of the acting entity and all
      other entities that control, are controlled by, or are under common
      control with that entity. For the purposes of this definition,
      "control" means (i) the power, direct or indirect, to cause the
      direction or management of such entity, whether by contract or
      otherwise, or (ii) ownership of fifty percent (50%) or more of the
      outstanding shares, or (iii) beneficial ownership of such entity.

      "You" (or "Your") shall mean an individual or Legal Entity
      exercising permissions granted by this License.

      "Source" form shall mean the preferred form for making modifications,
      including but not limited to software source code, documentation
      source, and configuration files.

      "Object" form shall mean any form resulting from mechanical
      transformation or translation of a Source form, including but
      not limited to compiled object code, generated documentation,
      and conversions to other media types.

      "Work" shall mean the work of authorship, whether in Source or
      Object form, made available under the License, as indicated by a
      copyright notice that is included in or attached to the work
      (an example is provided in the Appendix below).

      "Derivative Works" shall mean any work, whether in Source or Object
      form, that is based on (or derived from) the Work and for which the
      editorial revisions, annotations, elaborations, or other modifications
      represent, as a whole, an original work of authorship. For the purposes
      of this License, Derivative Works shall not include works that remain
      separable from, or merely link (or bind by name) to the interfaces of,
      the Work and Derivative Works thereof.

      "Contribution" shall mean any work of authorship, including
      the original version of the Work and any modifications or additions
      to that Work or Derivative Works thereof, that is intentionally
      submitted to Licensor for inclusion in the Work by the copyright owner
      or by an individual or Legal Entity authorized to submit on behalf of
      the copyright owner. For the purposes of this definition, "submitted"
      means any form of electronic, verbal, or written communication sent
      to the Licensor or its representatives, including but not limited to
      communication on electronic mailing lists, source code control systems,
      and issue tracking systems that are managed by, or on behalf of, the
      Licensor for the purpose of discussing and improving the Work, but
      excluding communication that is conspicuously marked or otherwise
      designated in writing by the copyright owner as "Not a Contribution."

      "Contributor" shall mean Licensor and any individual or Legal Entity
      on behalf of whom a Contribution has been received by Licensor and
      subsequently incorporated within the Work.

   2. Grant of Copyright License. Subject to the terms and conditions of
      this License, each Contributor hereby grants to You a perpetual,
      worldwide, non-exclusive, no-charge, royalty-free, irrevocable
      copyright license to reproduce, prepare Derivative Works of,
      publicly display, publicly perform, sublicense, and distribute the
      Work and such Derivative Works in Source or Object form.

   3. Grant of Patent License. Subject to the terms and conditions of
      this License, each Contributor hereby grants to You a perpetual,
      worldwide, non-exclusive, no-charge, royalty-free, irrevocable
      (except as stated in this section) patent license to make, have made,
      use, offer to sell, sell, import, and otherwise transfer the Work,
      where such license applies only to those patent claims licensable
      by such Contributor that are necessarily infringed by their
      Contribution(s) alone or by combination of their Contribution(s)
      with the Work to which such Contribution(s) was submitted. If You
      institute patent litigation against any entity (including a
      cross-claim or counterclaim in a lawsuit) alleging that the Work
      or a Contribution incorporated within the Work constitutes direct
      or contributory patent infringement, then any patent licenses
      granted to You under this License for that Work shall terminate
      as of the date such litigation is filed.

   4. Redistribution. You may reproduce and distribute copies of the
      Work or Derivative Works thereof in any medium, with or without
      modifications, and in Source or Object form, provided that You
      meet the following conditions:

      (a) You must give any other recipients of the Work or
          Derivative Works a copy of this License; and

      (b) You must cause any modified files to carry prominent notices
          stating that You changed the files; and

      (c) You must retain, in the Source form of any Derivative Works
          that You distribute, all copyright, patent, trademark, and
          attribution notices from the Source form of the Work,
          excluding those notices that do not pertain to any part of
          the Derivative Works; and

      (d) If the Work includes a "NOTICE" text file as part of its
          distribution, then any Derivative Works that You distribute must
          include a readable copy of the attribution notices contained
          within such NOTICE file, excluding those notices that do not
          pertain to any part of the Derivative Works, in at least one
          of the following places: within a NOTICE text file distributed
          as part of the Derivative Works; within the Source form or
          documentation, if provided along with the Derivative Works; or,
          within a display generated by the Derivative Works, if and
          wherever such third-party notices normally appear. The contents
          of the NOTICE file are for informational purposes only and
          do not modify the License. You may add Your own attribution
          notices within Derivative Works that You distribute, alongside
          or as an addendum to the NOTICE text from the Work, provided
          that such additional attribution notices cannot be construed
          as modifying the License.

      You may add Your own copyright statement to Your modifications and
      may provide additional or different license terms and conditions
      for use, reproduction, or distribution of Your modifications, or
      for any such Derivative Works as a whole, provided Your use,
      reproduction, and distribution of the Work otherwise complies with
      the conditions stated in this License.

   5. Submission of Contributions. Unless You explicitly state otherwise,
      any Contribution intentionally submitted for inclusion in the Work
      by You to the Licensor shall be under the terms and conditions of
      this License, without any additional terms or conditions.
      Notwithstanding the above, nothing herein shall supersede or modify
      the terms of any separate license agreement you may have executed
      with Licensor regarding such Contributions.

   6. Trademarks. This License does not grant permission to use the trade
      names, trademarks, service marks, or product names of the Licensor,
      except as required for reasonable and customary use in describing the
      origin of the Work and reproducing the content of the NOTICE file.

   7. Disclaimer of Warranty. Unless required by applicable law or
      agreed to in writing, Licensor provides the Work (and each
      Contributor provides its Contributions) on an "AS IS" BASIS,
      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
      implied, including, without limitation, any warranties or conditions
      of TITLE, NON-INFRINGEMENT, MERCHANTABILITY, or FITNESS FOR A
      PARTICULAR PURPOSE. You are solely responsible for determining the
      appropriateness of using or redistributing the Work and assume any
      risks associated with Your exercise of permissions under this License.

   8. Limitation of Liability. In no event and under no legal theory,
      whether in tort (including negligence), contract, or otherwise,
      unless required by applicable law (such as deliberate and grossly
      negligent acts) or agreed to in writing, shall any Contributor be
      liable to You for damages, including any direct, indirect, special,
      incidental, or consequential damages of any character arising as a
      result of this License or out of the use or inability to use the
      Work (including but not limited to damages for loss of goodwill,
      work stoppage, computer failure or malfunction, or any and all
      other commercial damages or losses), even if such Contributor
      has been advised of the possibility of such damages.

   9. Accepting Warranty or Additional Liability. While redistributing
      the Work or Derivative Works thereof, You may choose to offer,
      and charge a fee for, acceptance of support, warranty, indemnity,
      or other liability obligations and/or rights consistent with this
      License. However, in accepting such obligations, You may act only
      on Your own behalf and on Your sole responsibility, not on behalf
      of any other Contributor, and only if You agree to indemnify,
      defend, and hold each Contributor harmless for any liability
      incurred by, or claims asserted against, such Contributor by reason
      of your accepting any such warranty or additional liability.

   END OF TERMS AND CONDITIONS
"""


@dataclass(frozen=True)
class ThirdPartyNoticeSpec:
    name: str
    version: str
    spdx: str
    url: str
    license_relpath: str
    append_apache_2: bool = False


RUNTIME_THIRD_PARTY: tuple[ThirdPartyNoticeSpec, ...] = (
    ThirdPartyNoticeSpec(
        name="GLFW",
        version="3.5.1",
        spdx="Zlib",
        url="https://github.com/glfw/glfw",
        license_relpath="ThirdParty/GLFW/LICENSE.md",
    ),
    ThirdPartyNoticeSpec(
        name="Glad",
        version="v2.0.8",
        spdx="(WTFPL OR CC0-1.0) AND Apache-2.0 AND MIT",
        url="https://github.com/Dav1dde/glad",
        license_relpath="ThirdParty/Glad/LICENSE",
        append_apache_2=True,
    ),
    ThirdPartyNoticeSpec(
        name="stb_image",
        version="v2.34",
        spdx="MIT OR Unlicense",
        url="https://github.com/nothings/stb",
        license_relpath="ThirdParty/StbImage/LICENSE",
    ),
    ThirdPartyNoticeSpec(
        name="cgltf",
        version="v1.15",
        spdx="MIT",
        url="https://github.com/jkuhlmann/cgltf",
        license_relpath="ThirdParty/Cgltf/LICENSE",
    ),
)

FEATURE_CAP_LINK_REWRITES: tuple[tuple[str, str], ...] = (
    (
        "[DocumentationRules.md](../Standards/DocumentationRules.md)",
        "`DocumentationRules.md` (repository doc)",
    ),
    (
        "[Scope.md](Scope.md)",
        "`Scope.md` (repository doc)",
    ),
)


def parse_project_version(cmake_lists_path: Path) -> str:
    text = cmake_lists_path.read_text(encoding="utf-8")
    match = re.search(r"project\s*\(\s*MJQEngine\s+[^)]*?\bVERSION\s+([0-9]+\.[0-9]+\.[0-9]+)", text, re.S)
    if not match:
        raise ValueError(f"Could not parse MJQEngine VERSION from {cmake_lists_path}")
    return match.group(1)


def validate_configs(configs: list[str]) -> list[str]:
    normalized: list[str] = []
    seen: set[str] = set()
    canon_map = {c.lower(): c for c in VALID_CONFIGS}
    for raw in configs:
        key = raw.strip().lower()
        if key not in canon_map:
            raise ValueError(f"Unsupported configuration '{raw}' (allowed: {', '.join(VALID_CONFIGS)})")
        canon = canon_map[key]
        if canon not in seen:
            seen.add(canon)
            normalized.append(canon)
    if not normalized:
        raise ValueError("At least one build configuration must be specified.")
    if "Release" in seen and "RelWithDebInfo" in seen:
        raise ValueError(
            "Cannot pack both 'Release' and 'RelWithDebInfo' into the same SDK archive: "
            "both produce unsuffixed binaries (.lib/.dll) and would silently overwrite each other."
        )
    return normalized


def build_third_party_notices(repo_root: Path) -> str:
    lines: list[str] = [
        "MJQEngine Third-Party Software Notices",
        "======================================",
        "",
        "This file lists the third-party runtime libraries compiled into MJQEngine SDK",
        "binaries, together with their applicable license texts.",
        "",
    ]
    for spec in RUNTIME_THIRD_PARTY:
        lic_path = repo_root / spec.license_relpath
        if not lic_path.is_file():
            raise FileNotFoundError(f"Missing third-party license file: {lic_path}")
        lic_text = lic_path.read_text(encoding="utf-8").strip()
        if not lic_text:
            raise ValueError(f"Third-party license file is empty: {lic_path}")
        lines.extend(
            [
                "------------------------------------------------------------------------",
                f"Component: {spec.name}",
                f"Version:   {spec.version}",
                f"License:   {spec.spdx}",
                f"Source:    {spec.url}",
                "------------------------------------------------------------------------",
                "",
                lic_text,
                "",
            ]
        )
        if spec.append_apache_2:
            lines.extend(
                [
                    "Full text of the Apache License, Version 2.0 (referenced above):",
                    "",
                    APACHE_2_0_TEXT.strip(),
                    "",
                ]
            )
    lines.extend(
        [
            "------------------------------------------------------------------------",
            "Note on test-only dependencies:",
            "Catch2 v3.16.1 (BSL-1.0) is used solely for development-time unit tests",
            "and is NOT compiled into or distributed with MJQEngine SDK binaries.",
            "------------------------------------------------------------------------",
            "",
        ]
    )
    return "\n".join(lines)


def rewrite_feature_capabilities_links(text: str) -> str:
    updated = text
    for src, dst in FEATURE_CAP_LINK_REWRITES:
        updated = updated.replace(src, dst)
    return updated


def strip_front_matter(text: str) -> str:
    lines = text.lstrip("\ufeff").splitlines()
    if not lines or lines[0].strip() != "---":
        return text
    for idx in range(1, len(lines)):
        if lines[idx].strip() == "---":
            return "\n".join(lines[idx + 1 :])
    return text


def extract_body_links(text: str) -> list[tuple[int, str]]:
    body = strip_front_matter(text)
    results: list[tuple[int, str]] = []
    in_fence = False
    fence_char = ""
    fence_len = 0
    for lineno, line in enumerate(body.splitlines(), start=1):
        fence_match = FENCE_RE.match(line)
        if fence_match:
            marker = fence_match.group(1)
            if not in_fence:
                in_fence = True
                fence_char = marker[0]
                fence_len = len(marker)
            elif marker[0] == fence_char and len(marker) >= fence_len and line.strip() == marker:
                in_fence = False
            continue
        if in_fence:
            continue
        cleaned = INLINE_CODE_RE.sub(lambda m: " " * len(m.group(0)), line)
        for match in INLINE_LINK_RE.finditer(cleaned):
            results.append((lineno, match.group(1).strip()))
    return results


def resolve_case_sensitive(
    base_dir: Path,
    raw_rel_path: str,
    boundary_root: Path | None = None,
) -> tuple[bool, str]:
    if "\\" in raw_rel_path:
        return False, "contains backslash '\\'"
    decoded = urllib.parse.unquote(raw_rel_path)
    if decoded.startswith("/"):
        return False, "root-absolute path is not allowed"
    cur = base_dir.resolve()
    for seg in decoded.split("/"):
        if seg in ("", "."):
            continue
        if seg == "..":
            cur = cur.parent
            continue
        if not cur.is_dir():
            return False, f"parent directory does not exist: {cur}"
        entries = os.listdir(cur)
        if seg not in entries:
            lower_map = {e.lower(): e for e in entries}
            if seg.lower() in lower_map:
                return False, f"case mismatch '{seg}' vs '{lower_map[seg.lower()]}'"
            return False, f"target not found: '{decoded}'"
        cur = cur / seg
    if boundary_root is not None and not cur.resolve().is_relative_to(boundary_root.resolve()):
        return False, f"link escapes package boundary: '{decoded}'"
    return True, ""


def check_docs_links(docs_root: Path) -> list[str]:
    violations: list[str] = []
    for md_path in sorted(docs_root.rglob("*.md")):
        text = md_path.read_text(encoding="utf-8", errors="replace")
        for lineno, raw_target in extract_body_links(text):
            target = raw_target.split(" ", 1)[0].strip("<>")
            if not target:
                continue
            if target.lower().startswith(("http://", "https://", "mailto:", "file://", "#")):
                continue
            path_part = target.split("#", 1)[0].split("?", 1)[0]
            if not path_part:
                continue
            ok, reason = resolve_case_sensitive(md_path.parent, path_part, boundary_root=docs_root)
            if not ok:
                rel = md_path.relative_to(docs_root).as_posix()
                violations.append(f"docs/{rel}:{lineno}: broken link '{target}' ({reason})")
    return violations


def run_cmd(cmd: list[str], cwd: Path | None = None, capture: bool = False) -> subprocess.CompletedProcess[str]:
    print(f"  > {' '.join(cmd)}")
    proc = subprocess.run(
        cmd,
        cwd=str(cwd) if cwd else None,
        text=True,
        encoding="utf-8",
        errors="replace",
        capture_output=capture,
        check=False,
    )
    return proc


def check_msvc_env() -> None:
    if os.name == "nt" and not (os.environ.get("INCLUDE") or os.environ.get("VCToolsInstallDir")):
        raise EnvironmentError(
            "MSVC environment is not initialized (INCLUDE / VCToolsInstallDir is empty). "
            "Run inside Developer PowerShell for VS 2022 or after vcvars64.bat."
        )


def config_suffix(cfg: str) -> str:
    return "d" if cfg == "Debug" else ""


def verify_staging_contents(stage_dir: Path, variant: str, configs: list[str]) -> None:
    requested = {c.lower() for c in configs}
    cmake_dir = stage_dir / "lib" / "cmake" / "MJQEngine"
    if not cmake_dir.is_dir():
        raise RuntimeError(f"Missing CMake export directory: {cmake_dir}")

    # Check requested vs unexpected MJQEngineTargets-<cfg>.cmake
    found_targets: set[str] = set()
    for p in cmake_dir.glob("MJQEngineTargets-*.cmake"):
        cfg_name = p.stem.removeprefix("MJQEngineTargets-").lower()
        found_targets.add(cfg_name)
    missing_targets = requested - found_targets
    extra_targets = found_targets - requested
    if missing_targets:
        raise RuntimeError(f"Missing MJQEngineTargets config files for {variant}: {sorted(missing_targets)}")
    if extra_targets:
        raise RuntimeError(f"Unexpected residual MJQEngineTargets config files for {variant}: {sorted(extra_targets)}")

    lib_dir = stage_dir / "lib"
    bin_dir = stage_dir / "bin"
    expected_libs: set[str] = set()
    expected_dlls: set[str] = set()
    for cfg in configs:
        suf = config_suffix(cfg)
        if variant == "static":
            for mod in STATIC_MODULE_NAMES:
                expected_libs.add(f"{mod}{suf}.lib")
        else:
            expected_libs.add(f"MJQEngine{suf}.lib")
            expected_dlls.add(f"MJQEngine{suf}.dll")

    actual_libs = {p.name for p in lib_dir.glob("*.lib")}
    missing_libs = expected_libs - actual_libs
    extra_libs = actual_libs - expected_libs
    if missing_libs:
        raise RuntimeError(f"Missing libraries in {variant} staging: {sorted(missing_libs)}")
    if extra_libs:
        raise RuntimeError(f"Unexpected residual libraries in {variant} staging: {sorted(extra_libs)}")

    if variant == "shared":
        actual_dlls = {p.name for p in bin_dir.glob("*.dll")} if bin_dir.is_dir() else set()
        missing_dlls = expected_dlls - actual_dlls
        extra_dlls = actual_dlls - expected_dlls
        if missing_dlls:
            raise RuntimeError(f"Missing DLLs in shared staging: {sorted(missing_dlls)}")
        if extra_dlls:
            raise RuntimeError(f"Unexpected residual DLLs in shared staging: {sorted(extra_dlls)}")
    elif bin_dir.is_dir():
        unexpected_dlls = sorted(p.name for p in bin_dir.glob("*.dll"))
        if unexpected_dlls:
            raise RuntimeError(f"Unexpected DLLs in static staging: {unexpected_dlls}")

    residual_pdbs = sorted(p.relative_to(stage_dir).as_posix() for p in stage_dir.rglob("*.pdb"))
    if residual_pdbs:
        raise RuntimeError(f"Unexpected residual PDB files in {variant} staging (ADR-0013 D1): {residual_pdbs}")

    shaders_dir = stage_dir / "share" / "MJQEngine" / "Shaders"
    if not shaders_dir.is_dir() or not any(shaders_dir.iterdir()):
        raise RuntimeError(f"Missing shaders in staging: {shaders_dir}")

    notices = stage_dir / "ThirdPartyNotices.txt"
    if not notices.is_file() or notices.stat().st_size == 0:
        raise RuntimeError(f"Missing or empty ThirdPartyNotices.txt in staging: {notices}")


def assemble_sdk_docs(repo_root: Path, stage_dir: Path, version: str) -> None:
    docs_out = stage_dir / "docs"
    (docs_out / "SDK").mkdir(parents=True, exist_ok=True)
    (docs_out / "Architecture" / "Modules").mkdir(parents=True, exist_ok=True)
    (docs_out / "Project").mkdir(parents=True, exist_ok=True)

    for md in (repo_root / "Docs" / "SDK").glob("*.md"):
        shutil.copy2(md, docs_out / "SDK" / md.name)

    for md in (repo_root / "Docs" / "Architecture" / "Modules").glob("*.md"):
        shutil.copy2(md, docs_out / "Architecture" / "Modules" / md.name)

    feat_src = repo_root / "Docs" / "Project" / "FeatureCapabilities.md"
    feat_text = feat_src.read_text(encoding="utf-8")
    (docs_out / "Project" / "FeatureCapabilities.md").write_text(
        rewrite_feature_capabilities_links(feat_text),
        encoding="utf-8",
        newline="\n",
    )

    readme_lines = [
        f"# MJQEngine SDK Documentation (v{version})",
        "",
        "## Quick Navigation",
        "",
        "- [QuickStart](SDK/QuickStart.md): Unpack, configure, build, and run `templates/SkyboxTemplate/`.",
        "- [ApiOverview](SDK/ApiOverview.md): `<MJQ/Engine.h>` contract, lifecycle, and module doc links.",
        "- [KnownLimitations](SDK/KnownLimitations.md): Scope boundaries, troubleshooting, and version compatibility.",
        "- [FeatureCapabilities](Project/FeatureCapabilities.md): Verified implementation status.",
        "",
        "> Note: YAML front-matter `Related` fields inside `Architecture/Modules/*.md` are repository",
        "> traceability metadata and are not guaranteed to resolve inside the standalone SDK archive.",
        "",
    ]
    (docs_out / "README.md").write_text("\n".join(readme_lines), encoding="utf-8", newline="\n")


def create_sdk_zip(stage_dir: Path, zip_path: Path, top_folder_name: str) -> None:
    if zip_path.exists():
        zip_path.unlink()
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for path in sorted(stage_dir.rglob("*")):
            rel = path.relative_to(stage_dir).as_posix()
            arcname = f"{top_folder_name}/{rel}"
            if path.is_dir():
                if not any(path.iterdir()):
                    zf.writestr(f"{arcname}/", "")
            else:
                zf.write(path, arcname)


def build_variant(
    repo_root: Path,
    variant: str,
    configs: list[str],
    output_dir: Path,
    version: str,
    skip_build: bool,
    no_zip: bool,
) -> tuple[Path, Path | None]:
    preset = VARIANT_PRESETS[variant]
    build_dir = repo_root / "out" / "b" / preset
    top_name = f"MJQEngine-SDK-{version}-windows-x64-{variant}"
    stage_dir = output_dir / top_name

    print(f"\n=== Packaging {top_name} (configs: {', '.join(configs)}) ===")

    if not skip_build:
        proc = run_cmd(["cmake", "--preset", preset], cwd=repo_root)
        if proc.returncode != 0:
            raise RuntimeError(f"CMake configure failed for preset '{preset}'")
        for cfg in configs:
            build_preset = f"{preset}-{cfg.lower()}"
            proc = run_cmd(["cmake", "--build", "--preset", build_preset], cwd=repo_root)
            if proc.returncode != 0:
                raise RuntimeError(f"CMake build failed for preset '{build_preset}'")
    else:
        if not build_dir.is_dir():
            raise FileNotFoundError(f"--skip-build specified, but build directory does not exist: {build_dir}")
        for cfg in configs:
            suf = config_suffix(cfg)
            if variant == "shared":
                expected_artifacts = [
                    build_dir / "bin" / cfg / f"MJQEngine{suf}.dll",
                    build_dir / "lib" / cfg / f"MJQEngine{suf}.lib",
                ]
            else:
                expected_artifacts = [
                    build_dir / "lib" / cfg / f"{mod}{suf}.lib"
                    for mod in STATIC_MODULE_NAMES
                ]
            for expected_bin in expected_artifacts:
                if not expected_bin.is_file():
                    raise FileNotFoundError(
                        f"--skip-build missing artifact for {variant}/{cfg}: {expected_bin}"
                    )

    # Always start from a clean staging directory to prevent stale artifacts.
    if stage_dir.exists():
        shutil.rmtree(stage_dir)
    stage_dir.mkdir(parents=True, exist_ok=True)

    for cfg in configs:
        proc = run_cmd(
            ["cmake", "--install", str(build_dir), "--config", cfg, "--prefix", str(stage_dir)],
            cwd=repo_root,
        )
        if proc.returncode != 0:
            raise RuntimeError(f"CMake install failed for {variant}/{cfg}")

    # Copy template (exclude any build artifacts if present locally).
    tmpl_dst = stage_dir / "templates" / "SkyboxTemplate"
    tmpl_dst.mkdir(parents=True, exist_ok=True)
    for fname in ("CMakeLists.txt", "Main.cpp", "UserApp.h", "UserApp.cpp", "README.md"):
        shutil.copy2(repo_root / "Templates" / "SkyboxTemplate" / fname, tmpl_dst / fname)

    # Ensure Assets directory exists for explicit zip directory entry.
    (stage_dir / "share" / "MJQEngine" / "Assets").mkdir(parents=True, exist_ok=True)

    # Assemble SDK docs and rewrite out-of-package links.
    assemble_sdk_docs(repo_root, stage_dir, version)

    # Write ThirdPartyNotices.txt (mandatory) and LICENSE (optional if present in repo root).
    notices_text = build_third_party_notices(repo_root)
    (stage_dir / "ThirdPartyNotices.txt").write_text(notices_text, encoding="utf-8", newline="\n")

    root_license = repo_root / "LICENSE"
    if root_license.is_file():
        shutil.copy2(root_license, stage_dir / "LICENSE")

    verify_staging_contents(stage_dir, variant, configs)
    print(f"  Staging verified: {stage_dir}")

    zip_path: Path | None = None
    if not no_zip:
        zip_path = output_dir / f"{top_name}.zip"
        create_sdk_zip(stage_dir, zip_path, top_name)
        size_mb = zip_path.stat().st_size / (1024 * 1024)
        print(f"  Archive created: {zip_path} ({size_mb:.2f} MB)")

    return stage_dir, zip_path


def verify_archive(
    repo_root: Path,
    zip_path: Path,
    top_folder_name: str,
    variant: str,
    configs: list[str],
) -> None:
    print(f"\n=== Verifying extracted archive: {zip_path.name} ===")
    with tempfile.TemporaryDirectory(prefix="mjq_sdk_verify_") as tmp:
        extract_root = Path(tmp) / "unpacked"
        with zipfile.ZipFile(zip_path, "r") as zf:
            zf.extractall(extract_root)
        sdk_root = extract_root / top_folder_name
        if not sdk_root.is_dir():
            raise RuntimeError(f"Expected top-level folder '{top_folder_name}' not found inside archive.")

        # 1. Check relative links inside packaged docs/**/*.md
        link_violations = check_docs_links(sdk_root / "docs")
        if link_violations:
            raise RuntimeError("Packaged docs link check failed:\n  " + "\n  ".join(link_violations))
        print("  docs/**/*.md link check: PASS")

        # 2. Configure & build extracted SkyboxTemplate for every requested config
        compiler_args = ["-DCMAKE_CXX_COMPILER=cl"] if os.name == "nt" else []
        tmpl_src = sdk_root / "templates" / "SkyboxTemplate"
        for cfg in configs:
            tmpl_build = Path(tmp) / f"skybox-{variant}-{cfg}"
            proc = run_cmd(
                [
                    "cmake",
                    "-S",
                    str(tmpl_src),
                    "-B",
                    str(tmpl_build),
                    "-G",
                    "Ninja",
                    *compiler_args,
                    f"-DCMAKE_BUILD_TYPE={cfg}",
                    f"-DCMAKE_PREFIX_PATH={sdk_root}",
                ]
            )
            if proc.returncode != 0:
                raise RuntimeError(f"SkyboxTemplate configure failed ({variant}/{cfg})")
            proc = run_cmd(["cmake", "--build", str(tmpl_build)])
            if proc.returncode != 0:
                raise RuntimeError(f"SkyboxTemplate build failed ({variant}/{cfg})")

            exe_path = tmpl_build / "SkyboxTemplate.exe"
            if not exe_path.is_file():
                raise RuntimeError(f"SkyboxTemplate.exe not found ({variant}/{cfg})")
            deployed_shaders = tmpl_build / "Shaders"
            if not deployed_shaders.is_dir() or len(list(deployed_shaders.iterdir())) < 6:
                raise RuntimeError(f"Shaders/ not deployed beside SkyboxTemplate.exe ({variant}/{cfg})")
            if variant == "shared":
                expected_dll = tmpl_build / f"MJQEngine{config_suffix(cfg)}.dll"
                if not expected_dll.is_file():
                    raise RuntimeError(f"Shared DLL not deployed beside SkyboxTemplate.exe: {expected_dll}")
            print(f"  SkyboxTemplate build & deploy ({variant}/{cfg}): PASS")

        # 3. Configure, build & run headless Tests/ConsumerTest for every requested config
        consumer_src = repo_root / "Tests" / "ConsumerTest"
        for cfg in configs:
            consumer_build = Path(tmp) / f"consumer-{variant}-{cfg}"
            proc = run_cmd(
                [
                    "cmake",
                    "-S",
                    str(consumer_src),
                    "-B",
                    str(consumer_build),
                    "-G",
                    "Ninja",
                    *compiler_args,
                    f"-DCMAKE_BUILD_TYPE={cfg}",
                    f"-DCMAKE_PREFIX_PATH={sdk_root}",
                ]
            )
            if proc.returncode != 0:
                raise RuntimeError(f"ConsumerTest configure failed ({variant}/{cfg})")
            proc = run_cmd(["cmake", "--build", str(consumer_build)])
            if proc.returncode != 0:
                raise RuntimeError(f"ConsumerTest build failed ({variant}/{cfg})")

            exe_path = consumer_build / "MJQConsumerTest.exe"
            if variant == "shared":
                expected_dll = consumer_build / f"MJQEngine{config_suffix(cfg)}.dll"
                if not expected_dll.is_file():
                    raise RuntimeError(f"Shared DLL not deployed beside MJQConsumerTest.exe: {expected_dll}")

            run_proc = run_cmd([str(exe_path)], cwd=consumer_build, capture=True)
            out = (run_proc.stdout + run_proc.stderr).strip()
            if run_proc.returncode != 0:
                raise RuntimeError(f"ConsumerTest failed ({variant}/{cfg}, exit {run_proc.returncode}): {out}")
            if "ConsumerTest SKIP" in out:
                print(f"  ConsumerTest ({variant}/{cfg}): SKIP ({out})")
            elif "ConsumerTest OK" in out:
                print(f"  ConsumerTest ({variant}/{cfg}): PASS ({out})")
            else:
                raise RuntimeError(f"ConsumerTest unexpected output ({variant}/{cfg}): {out}")


def run_self_test() -> int:
    failures: list[str] = []

    # 1. Version parsing
    try:
        version = parse_project_version(REPO_ROOT / "CMakeLists.txt")
        if not re.match(r"^\d+\.\d+\.\d+$", version):
            failures.append(f"Unexpected parsed version: {version}")
    except Exception as exc:  # noqa: BLE001
        failures.append(f"Version parsing failed: {exc}")

    # 2. Config conflict rejection
    try:
        validate_configs(["Release", "RelWithDebInfo"])
        failures.append("Expected Release + RelWithDebInfo to be rejected.")
    except ValueError:
        pass

    try:
        cfgs = validate_configs(["debug", "Release", "Debug"])
        if cfgs != ["Debug", "Release"]:
            failures.append(f"Expected deduplicated ['Debug', 'Release'], got {cfgs}")
    except ValueError as exc:
        failures.append(f"Valid configs rejected: {exc}")

    # 3. ThirdPartyNotices completeness (4 runtime libs + Apache-2.0 text for Glad)
    try:
        notices = build_third_party_notices(REPO_ROOT)
        for lib in ("GLFW", "Glad", "stb_image", "cgltf"):
            if f"Component: {lib}" not in notices:
                failures.append(f"ThirdPartyNotices missing component '{lib}'")
        for required_clause in (
            "Apache License",
            "Version 2.0",
            "source code control systems",
            "6. Trademarks.",
            "7. Disclaimer of Warranty.",
            "8. Limitation of Liability.",
            "9. Accepting Warranty or Additional Liability.",
            "END OF TERMS AND CONDITIONS",
        ):
            if required_clause not in notices:
                failures.append(f"ThirdPartyNotices missing Apache-2.0 clause: '{required_clause}'")
        for corrupted_clause in ("Limitation of Warranty", "source code code"):
            if corrupted_clause in notices:
                failures.append(f"ThirdPartyNotices contains corrupted Apache-2.0 text: '{corrupted_clause}'")
        if "Catch2" not in notices or "NOT compiled into" not in notices:
            failures.append("ThirdPartyNotices missing Catch2 exclusion note")
    except Exception as exc:  # noqa: BLE001
        failures.append(f"ThirdPartyNotices generation failed: {exc}")

    # 4. FeatureCapabilities link rewrite & doc link checker negative test
    with tempfile.TemporaryDirectory(prefix="mjq_pkg_selftest_") as tmp:
        docs_dir = Path(tmp) / "docs"
        (docs_dir / "Project").mkdir(parents=True)
        feat = (REPO_ROOT / "Docs" / "Project" / "FeatureCapabilities.md").read_text(encoding="utf-8")
        rewritten = rewrite_feature_capabilities_links(feat)
        (docs_dir / "Project" / "FeatureCapabilities.md").write_text(rewritten, encoding="utf-8", newline="\n")
        clean_issues = check_docs_links(docs_dir)
        if clean_issues:
            failures.append(f"Expected 0 link issues in rewritten FeatureCapabilities.md, got: {clean_issues}")

        bad_md = docs_dir / "BadLink.md"
        bad_md.write_text("See [Missing](DoesNotExist.md).\n", encoding="utf-8", newline="\n")
        (Path(tmp) / "outside.txt").write_text("outside", encoding="utf-8")
        escape_md = docs_dir / "Project" / "EscapeLink.md"
        escape_md.write_text("See [Escape](../../outside.txt).\n", encoding="utf-8", newline="\n")
        bad_issues = check_docs_links(docs_dir)
        if not any("DoesNotExist.md" in v for v in bad_issues):
            failures.append(f"Expected broken link violation for DoesNotExist.md, got: {bad_issues}")
        if not any("outside.txt" in v and "escapes package boundary" in v for v in bad_issues):
            failures.append(f"Expected boundary escape violation for ../../outside.txt, got: {bad_issues}")

    if failures:
        print("PackageSdk SELF-TEST FAILED:")
        for item in failures:
            print(f"  - {item}")
        return 1

    print(
        "PackageSdk SELF-TEST PASSED: version parsing, config conflict guard, "
        "ThirdPartyNotices (4 runtime libs + Apache-2.0), link rewrite, and link checker verified."
    )
    return 0


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="MJQEngine SDK packager and verifier.")
    parser.add_argument("--variant", choices=("static", "shared", "both"), default="both")
    parser.add_argument("--configs", nargs="+", default=["Debug", "Release"])
    parser.add_argument("--output-dir", type=Path, default=REPO_ROOT / "out" / "sdk")
    parser.add_argument("--skip-build", action="store_true", help="Reuse existing out/b/<preset> builds.")
    parser.add_argument("--no-zip", action="store_true", help="Create staging directories only.")
    parser.add_argument("--verify", action="store_true", help="Extract zip(s) and verify docs/template/ConsumerTest.")
    parser.add_argument("--self-test", action="store_true", help="Run self-tests without building.")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.self_test:
        return run_self_test()

    try:
        configs = validate_configs(args.configs)
        version = parse_project_version(REPO_ROOT / "CMakeLists.txt")
        check_msvc_env()
    except (ValueError, EnvironmentError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.verify and args.no_zip:
        print("ERROR: --verify requires zip archives (cannot combine with --no-zip).", file=sys.stderr)
        return 2

    variants = ["static", "shared"] if args.variant == "both" else [args.variant]
    output_dir = args.output_dir.resolve()
    output_dir.mkdir(parents=True, exist_ok=True)

    try:
        for variant in variants:
            top_name = f"MJQEngine-SDK-{version}-windows-x64-{variant}"
            _, zip_path = build_variant(
                repo_root=REPO_ROOT,
                variant=variant,
                configs=configs,
                output_dir=output_dir,
                version=version,
                skip_build=args.skip_build,
                no_zip=args.no_zip,
            )
            if args.verify and zip_path is not None:
                verify_archive(REPO_ROOT, zip_path, top_name, variant, configs)
    except FileNotFoundError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    except Exception as exc:  # noqa: BLE001
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

    print("\nPackageSdk COMPLETED SUCCESSFULLY.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
