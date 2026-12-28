#!/usr/bin/env python3
# NeoBandit: compiles the shaders ahead for Direct3D 11 and 12, from the ones made for Vulkan. Run it after
# vulkan/makeshaders.py (Ubuntu: spirv-cross), with Microsoft's compiler, from the Windows SDK or its package
# Microsoft.Windows.SDK.CPP. It runs in Wine too, with the d3dcompiler_47.dll next to it:
#
#   FXC="wine FOLDER/fxc.exe" WINEDLLOVERRIDES=d3dcompiler_47=n core/graphics/direct3d/makeshaders.py
#
# It writes shaders.inc next to it; --check only tells whether the one there is from Vulkan's of now.
# Their registers: b0 has ShaderValues, b1 the constants (4 bytes each, in the order of their numbers), t0 and s0
# the picture, t1 and s1 the previous pass. They are for the oldest graphics cards that the driver model of
# Windows 10 has (shader model 4.0).
import hashlib
import os
import pathlib
import re
import shlex
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).parent


def members(text, struct_name):
    """What goes from the vertices to the pixels, by number: its type and name."""
    body = re.search(r"struct " + struct_name + r"\n\{\n(.*?)\};", text, re.S)
    return {int(m[3]): (m[1], m[2]) for m in re.finditer(r"(\w+) (\w+) : TEXCOORD(\d+);", body[1])} if body else {}


def convert(text, names):
    # The only values that have no number in SPIR-V.
    text, found = re.subn(r"^(cbuffer \w+)$", r"\1 : register(b0)", text, flags=re.M)
    assert found <= 1
    if names:
        text = re.sub(r"#ifndef SPIRV_CROSS_CONSTANT_ID_\d+\n.*\n#endif\n", "", text)
        head = "cbuffer Constants : register(b1)\n{\n"
        for number, each in enumerate(names.split("|")):
            kind = each.split(":")[1]
            head += f"    {kind} SPIRV_CROSS_CONSTANT_ID_{number} : packoffset(c{number // 4}.{'xyzw'[number % 4]});\n"
        text = head + "};\n" + text
    return text


def main():
    source = (HERE.parent / "vulkan" / "shaders.inc").read_text()
    made_from = hashlib.sha256(source.encode()).hexdigest()
    head = f"// Made by makeshaders.py from Vulkan's {made_from}\n"
    file = HERE / "shaders.inc"
    if "--check" in sys.argv:
        sys.exit(None if file.exists() and file.read_text().startswith(head) else "Direct3D's shaders.inc is out of date: run its makeshaders.py")

    codes = {name: [int(word, 16) for word in re.findall(r"0x[0-9a-f]+", body)]
             for name, body in re.findall(r"uint32_t (\w+)\[\] = \{(.*?)\};", source, re.S)}
    shaders = re.findall(r'^    \{"(\w+)", .*, "(.*)"\},$', source, re.M)
    fxc = shlex.split(os.environ.get("FXC", "fxc.exe"))
    result = head
    table = "static constexpr CompiledShader COMPILED_SHADERS[] = {\n"
    with tempfile.TemporaryDirectory() as folder:
        for name, names in shaders:
            texts = {}
            for stage in "vert", "frag":
                words = codes[f"{name}_{stage}"]
                binary = pathlib.Path(folder) / "shader.spv"
                binary.write_bytes(struct.pack(f"<{len(words)}I", *words))
                texts[stage] = subprocess.run(["spirv-cross", "--hlsl", "--shader-model", "40", binary], check=True, capture_output=True, text=True).stdout
            # The pixels' shader lists all that the vertices' gives, also what it doesn't read: Direct3D matches them by their place.
            given, read = members(texts["vert"], "SPIRV_Cross_Output"), members(texts["frag"], "SPIRV_Cross_Input")
            assert set(read) <= set(given)
            if read:
                fields = "".join(f"    {kind} {read[n][1] if n in read else f'unread{n}'} : TEXCOORD{n};\n" for n, (kind, _) in sorted(given.items()))
                texts["frag"] = re.sub(r"(struct SPIRV_Cross_Input\n\{\n).*?(\};)", lambda m: m[1] + fields + m[2], texts["frag"], flags=re.S)
            for stage, profile in ("vert", "vs_4_0"), ("frag", "ps_4_0"):
                text = convert(texts[stage], names)
                (pathlib.Path(folder) / "shader.hlsl").write_text(text)
                done = subprocess.run(fxc + ["/nologo", "/T", profile, "/E", "main", "/O3", "/Qstrip_debug", "/Qstrip_reflect", "/Fo", "shader.dxbc", "shader.hlsl"],
                                      cwd=folder, capture_output=True, text=True)
                if done.returncode != 0:
                    sys.exit(f"{name}: {done.stdout}{done.stderr}\n" + "\n".join(f"{i + 1}: {line}" for i, line in enumerate(text.split("\n"))))
                code = (pathlib.Path(folder) / "shader.dxbc").read_bytes()
                words = struct.unpack(f"<{len(code) // 4}I", code)
                result += f"static constexpr uint32_t {name}_{stage}[] = {{\n"
                for i in range(0, len(words), 16):
                    result += ",".join(f"{word:#x}" for word in words[i:i + 16]) + ",\n"
                result += "};\n"
            table += f'    {{"{name}", {name}_vert, sizeof({name}_vert), {name}_frag, sizeof({name}_frag), "{names}"}},\n'
    if not shaders:
        sys.exit("No shaders in Vulkan's")
    result += table + "};\n"
    file.write_text(result)
    print(f"{len(shaders)} shaders, {len(result) // 1024} KB")


main()
