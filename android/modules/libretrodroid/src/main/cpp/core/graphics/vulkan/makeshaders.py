#!/usr/bin/env python3
# NeoBandit: compiles the shaders ahead for Vulkan (SPIR-V), so the apps don't carry a compiler.
# Run it after changing any shader (Ubuntu: glslang-tools and spirv-tools):
#
#   cmake -S android/modules/libretrodroid/src/main/cpp/desktop -B BUILD -G Ninja && ninja -C BUILD print-shaders
#   BUILD/print-shaders | android/modules/libretrodroid/src/main/cpp/core/graphics/vulkan/makeshaders.py [--check]
#
# It writes shaders.inc next to it; --check only tells whether the one there is up to date.
# The sources are in OpenGL ES 2's language. What changes for Vulkan:
#   - inputs and outputs get numbers, the pictures too: "texture" is 0 and "previousPass" is 1
#   - the other uniforms are push constants, laid out as ShaderValues
#   - the constants (the sources' first "#define"s) can get other values when the shader is used
import pathlib
import re
import struct
import subprocess
import sys
import tempfile

VALUES = """layout(push_constant) uniform Values {
    vec4 foregroundBounds;
    vec2 textureSize, consoleSize, direction, shownSize;
    float screenDensity, blendFactor, opacity;
};
"""
PICTURES = {"texture": 0, "previousPass": 1}
INPUTS = {"vPosition": 0, "vCoordinate": 1, "vColor": 2}


def convert(source, stage, constants, places):
    source = re.sub(r"^#define (\w+) .*\n", lambda m: "" if m[1] in constants else m[0], source, flags=re.M)
    source = re.sub(r"^\s*uniform [^;]*?sampler2D (\w+);", lambda m: f"layout(set = 0, binding = {PICTURES[m[1]]}) uniform sampler2D {m[1]};", source, flags=re.M)
    source = re.sub(r"^\s*uniform (?!sampler2D)[^;]*;", "", source, flags=re.M)
    source = re.sub(r"^\s*attribute ([^;]*?)(\w+);", lambda m: f"layout(location = {INPUTS[m[2]]}) in {m[1]}{m[2]};", source, flags=re.M)

    def varying(match):
        if stage == "vert":
            places[match[2]] = len(places)
        elif match[2] not in places:
            return ""  # Declared, not used.
        return f"layout(location = {places[match[2]]}) {'out' if stage == 'vert' else 'in'} {match[1]}{match[2]};"

    source = re.sub(r"^\s*varying ([^;]*?)(\w+);", varying, source, flags=re.M)
    head = "#version 450\n#define texture2D(image, place) textureLod(image, place, 0.0)\n#define texture sourceTexture\n"
    if stage == "frag":
        head += "layout(location = 0) out vec4 resultColor;\n#define gl_FragColor resultColor\n"
    for number, (name, value) in enumerate(constants.items()):
        head += f"layout(constant_id = {number}) const {'float' if '.' in value else 'int'} {name} = {value};\n"
    return head + VALUES + source


def compile(source, stage, folder):
    text, binary = folder / f"shader.{stage}", folder / "shader.spv"
    text.write_text(source)
    done = subprocess.run(["glslangValidator", "-V", "--target-env", "vulkan1.0", "-o", binary, text], capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit(done.stdout + "\n" + "\n".join(f"{i + 1}: {line}" for i, line in enumerate(source.split("\n"))))
    subprocess.run(["spirv-opt", "-O", "--strip-debug", binary, "-o", binary], check=True)
    words = binary.read_bytes()
    # The third word tells the compiler's version: without it, any gives the same file.
    return [word if i != 2 else 0 for i, word in enumerate(struct.unpack(f"<{len(words) // 4}I", words))]


def main():
    shaders = re.split(r"^@shader ", sys.stdin.read(), flags=re.M)[1:]
    result = "// Made by makeshaders.py: change the shaders where they are written, and run it.\n"
    table = "static constexpr CompiledShader COMPILED_SHADERS[] = {\n"
    with tempfile.TemporaryDirectory() as temporary:
        for shader in shaders:
            head, vertex, fragment = re.split(r"^@(?:vertex|fragment)\n", shader, flags=re.M)
            name = head.split()[0]
            constants = dict(re.findall(r"^@constant (\w+) (\S+)$", head, flags=re.M))
            places = {}
            for stage, source in ("vert", vertex), ("frag", fragment):
                words = compile(convert(source, stage, constants, places), stage, pathlib.Path(temporary))
                result += f"static constexpr uint32_t {name}_{stage}[] = {{\n"
                for i in range(0, len(words), 16):
                    result += ",".join(f"{word:#x}" for word in words[i:i + 16]) + ",\n"
                result += "};\n"
            names = "|".join(f"{key}:{'float' if '.' in value else 'int'}" for key, value in constants.items())
            table += f'    {{"{name}", {name}_vert, sizeof({name}_vert), {name}_frag, sizeof({name}_frag), "{names}"}},\n'
    result += table + "};\n"
    file = pathlib.Path(__file__).with_name("shaders.inc")
    if not shaders:
        sys.exit("No shaders in the input")
    if "--check" in sys.argv:
        sys.exit(None if file.exists() and file.read_text() == result else "shaders.inc is out of date: run makeshaders.py")
    file.write_text(result)
    print(f"{len(shaders)} shaders, {len(result) // 1024} KB")


main()
