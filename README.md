## STCLONE
A clone of Shadertoy, for me to learn more about shaders. It runs GLSL fragment shaders in a native window, including multipass shaders with Buffers A-D, the Common tab and image textures. Shaders copied from Shadertoy run unmodified. It also runs vertex shaders in the style of [vertexshaderart.com](https://www.vertexshaderart.com), as passes of their own (see [Vertex passes](#vertex-passes)).

### Requirements
- SDL2
- GLEW
- OpenGL 3.3 and a C++17 compiler
- Tests use [catch2](https://github.com/catchorg/Catch2) (included in `test/catch`).
- Images are loaded with [stb_image](https://github.com/nothings/stb) (included in `src/external`).

### Building
```
make            # builds ./stclone and bin/test_shader
make stclone    # just the program
make clean
```

### Running
```
./stclone [-W width] [-H height] [-a buf_a.frag] [-b buf_b.frag] [-c buf_c.frag] [-d buf_d.frag] [-C common.glsl] [shader.frag | shader.vert]
```
`shader.frag` is the Image pass drawn to the window. A `.vert` file makes it a vertex pass instead, as can any buffer's file. It defaults to `shader/default.frag`. Paths are relative to the current directory (so run from the repo root).

| Key | Action |
|---|---|
| `r` | Reload every shader, the common file and any images. If they all load buffers are cleared and the frame count restarts at 0 |
| `p` | Pause |
| `q` | Quit |

`r` keeps the old program for any pass that fails to compile - this prevents a typo from killing the window.

### Two kinds of shader

**Shadertoy style.** A fragment shader with no `#version` line that defines `mainImage()` is wrapped automatically, so the usual Shadertoy names work: `iTime`, `iTimeDelta`, `iFrame`, `iFrameRate`, `iResolution`, `iMouse`, `iChannel0-3` and `iChannelResolution`. `iDate`, `iSampleRate` and `iChannelTime` aren't supported, and a shader that uses them fails to compile. Compile errors report line numbers in your file.

```glsl
void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    vec2 uv = fragCoord / iResolution.xy;
    fragColor = vec4(0.5 + 0.5 * cos(iTime + uv.xyx + vec3(0, 2, 4)), 1.0);
}
```

**Native.** A shader with a `#version` line is compiled as-is and declares the uniforms it needs (see `shader/default.frag`):

| Uniform | Type | |
|---|---|---|
| `i_time` | `float` | Seconds since start |
| `i_time_delta` | `float` | Seconds since the last frame |
| `i_frame` | `int` | Frame number, 0 after start and after `r` |
| `i_resolution` | `vec2` | Size of the pass's output in pixels |
| `i_mouse` | `vec4` | `xy` cursor position, `zw` click position while the left button is held (0 otherwise). Window coordinates, y down |
| `i_channel0` - `i_channel3` | `sampler2D` | Channel inputs |
| `i_channel_resolution[4]` | `vec3` | Size of each channel input |
| `i_mouse_ndc` | `vec2` | Cursor position, -1 to 1 with y up, button or not (vertexshaderart.com's `mouse`) |
| `i_vertex_count` | `float` | The pass's vertex count |
| `i_background` | `vec4` | The pass's clear colour |

Fragment passes are drawn by a built-in vertex shader: one triangle covering the whole target, made from `gl_VertexID`. It passes the clip space position to the fragment shader as `position_out`. `gl_FragCoord.xy` gives the pixel coordinate directly.

### iMouse
`iMouse` follows Shadertoy's rules (y up):
- `xy`: cursor position, only updated while the left button is held
- `abs(zw)`: position of the last click
- `z > 0` while the button is held, negative after release
- `w > 0` only on the frame of the click

`shader/st_mouse.frag` draws each of these.

### Buffers and channels
`-a` to `-d` add Buffers A-D, or the Image pass's file can name them itself (see [Pipeline directives](#pipeline-directives)). Each frame they run in the order A, B, C, D, then the Image pass. A buffer is a floating point (RGBA32F) texture, the size of the window unless [given its own size](#buffer-size). It keeps its contents between frames.

By default `iChannel<i>` reads Buffer `<i>` in every pass (A on 0, B on 1, ...) if that buffer is loaded, and is black otherwise. Override that with lines like these anywhere in a shader file:

```glsl
// @iChannel0 = B
// @iChannel1 = A
// @iChannel2 = tex/noise256.png
// @iChannel3 = none
```

The value is a buffer letter, `none`, or an image file (PNG, JPG, BMP, TGA, ...) relative to the shader file. Ordinary comments such as `// iChannel0: noise` are ignored, as only lines with the `@` count.

The value can be followed by sampler options, as in Shadertoy's channel settings:

```glsl
// @iChannel0 = tex/pixels8.png filter=nearest wrap=clamp vflip=false
// @iChannel1 = A filter=mipmap
```

| Option | Values | Default for images | Default for buffers |
|---|---|---|---|
| `filter` | `nearest`, `linear`, `mipmap` | `mipmap` | `linear` |
| `wrap` | `clamp`, `repeat` | `repeat` | `clamp` |
| `vflip` | `true`, `false` | `true` (`v = 0` is the bottom of the image) | (images only) |

The options belong to the channel, not the input, so two passes can read the same buffer or image with different settings. `shader/st_sampler.frag` shows the difference.

Reading a buffer gives:
- an earlier pass (e.g. B reading A): its output from this frame
- the same pass, or a later one: its output from the previous frame

so a buffer can read its own previous frame for feedback effects as it would on Shadertoy.

### Common
`-C common.glsl` (or a `// @common` line, below) is the Common tab: code added to the start of every Shadertoy style pass (not native ones). In compile errors `1:N` is line N of the common file and `0:N` is line N of the pass.

### Pipeline directives
Rather than listing every file on the command line, the Image pass's file can name its buffers and common code:

```glsl
// @common  = common.glsl
// @bufferA = buf_a.frag
// @bufferB = buf_b.frag
```

so `./stclone shader/st_palette_image.frag` loads the whole pipeline. Paths are relative to the Image file. These lines are only read from the Image file, not from buffers or common code.

The command line takes precedence: `-a` replaces an `@bufferA` line, and `-C` replaces `@common`. The lines are read again on `r`, so you can add or remove a buffer while running.

### Buffer size
Add `size=WxH` to an `@buffer` line to give that buffer a fixed size, independent of the window (Shadertoy has no equivalent):

```glsl
// @bufferA = heightmap.frag size=1024x1024
```

Useful for things that shouldn't depend on the window like a square heightmap or a low resolution simulation. The size still applies if `-a` replaces the file, and changing it and pressing `r` resizes the buffer.

Inside a buffer with its own size:
- `iResolution` and `fragCoord` are in that buffer's pixels
- `iMouse` is scaled into that buffer's pixels too, so `length(fragCoord - iMouse.xy)` still finds the mouse (the native `i_mouse` stays in window pixels)

and a pass reading it sees its size in `iChannelResolution[i]`. Read it with normalized coordinates, e.g. `texture(iChannel0, fragCoord / iResolution.xy)` in a pass the size of the window rather than `texelFetch(iChannel0, ivec2(fragCoord), 0)` which only lines up when the sizes match.

Each buffer is two RGBA32F textures (16 bytes per pixel each), so 1024x1024 takes 32 MB and 4096x4096 512 MB.

### Vertex passes
A pass whose file ends in `.vert` is a vertex pass, as on [vertexshaderart.com](https://www.vertexshaderart.com): there is no geometry, just a vertex count. The shader runs once per vertex, works out `gl_Position` and `v_color` from the vertex's id, and the vertices are drawn as points, lines or triangles. `v_color` becomes the pixel colour.

```glsl
// @mode  = lines
// @count = 2000

void main()
{
    float t = vertex_id / vertex_count;
    float a = 6.2831853 * t * 50.0 + time;
    gl_Position = vec4(t * vec2(cos(a), sin(a)), 0.0, 1.0);
    v_color = vec4(1.0, t, 0.5, 1.0);
}
```

Run one on its own (`./stclone art.vert`), or as a buffer (`// @bufferA = art.vert`) that other passes read like any other.

**Names.** A `.vert` file with no `#version` line is wrapped. Both naming styles work:

| snake_case | vertexshaderart.com | |
|---|---|---|
| `vertex_id` | `vertexId` | This vertex, 0 to count - 1, as a `float` |
| `vertex_count` | `vertexCount` | The count, as a `float` |
| `time` | `time` | Seconds since start |
| `resolution` | `resolution` | Size of the pass's output in pixels (`vec2`) |
| `mouse` | `mouse` | Cursor position, -1 to 1 with y up, button or not |
| `background` | `background` | The pass's clear colour (`vec4`) |

The Shadertoy names (`iTime`, `iFrame`, `iMouse`, `iChannel0-3`, ...) work too, so a vertex pass can read buffers and images through its channels, set with `@iChannel` lines as usual. `texture2D` and `varying` from WebGL 1 work. `gl_PointSize` starts at 1 and `v_color` at white. `sound`, `volume`, `touch` and `soundRes` aren't supported. `time`, `mouse`, `resolution` and `background` are macros, so a variable with one of those names doesn't compile (as on vertexshaderart.com, where they are uniforms). A `.vert` file with a `#version` line is compiled as-is, and declares the [native uniforms](#two-kinds-of-shader) it needs and `out vec4 v_color`.

**Settings.** Lines in the `.vert` file:

| Setting | Values | Default |
|---|---|---|
| `// @mode = ` | `points`, `lines`, `line_strip`, `line_loop`, `triangles`, `triangle_strip`, `triangle_fan` (`tri_strip` and `tri_fan` also work) | `points` |
| `// @count = ` | 0 to 100000 | 10000 |
| `// @blend = ` | `none`, `premultiplied` (`src + (1 - src.a) * dst`), `additive` (`src + dst`) | `premultiplied` |
| `// @depth = ` | `true`, `false`: the depth test, against a depth buffer cleared each frame | `true` |
| `// @clear = ` | `R G B [A]`, or `none` to keep the previous contents | `0 0 0 1` |
| `// @fragment = ` | A fragment shader file, relative to the `.vert` file | v_color |

The same settings can go on an `@buffer` line, written `key=value` with commas in `clear`, and override the file's own:

```glsl
// @bufferB = particles.vert count=3000 blend=additive clear=0,0,0,0
```

A flat drawing with every vertex at the same `z` usually wants `depth = false`. With the test on, only the first thing drawn at each pixel shows.

**Fragment shader.** The default one outputs `v_color`. A `@fragment` file with no `#version` is wrapped WebGL 1 style: write `gl_FragColor`, and read `v_color` (already declared) and `gl_PointCoord` (0 to 1 across a point, e.g. for round points). With premultiplied blending, scale the colour by alpha yourself.

**Buffers.** A vertex pass in a buffer is cleared each frame by default. Its two textures swap every frame, so with `clear = none` it would draw on top of the frame from two frames ago, not the last one. For trails, let a fragment buffer keep the history and add the vertex pass to it each frame, as `examples/vertex/trails` does.

### Examples
| Command | |
|---|---|
| `./stclone shader/st_default.frag` | Shadertoy's default shader, unmodified |
| `./stclone shader/st_mouse.frag` | Shows the parts of `iMouse` |
| `./stclone shader/st_image.frag` | An image channel (`shader/tex/orient.png`) |
| `./stclone shader/st_sampler.frag` | Sampler options: nearest vs linear, repeat vs clamp, vflip |
| `./stclone shader/st_trail_image.frag` | Buffer reading its own previous frame (drag to paint) |
| `./stclone shader/st_glow_image.frag` | Two buffers, and channel overrides |
| `./stclone shader/st_palette_image.frag` | Common code shared by two passes |
| `./stclone shader/feedback_image.frag` | Feedback with native shaders |
| `./stclone examples/vertex/spiral.vert` | Points in a spiral, with vertexshaderart.com names and a round point fragment shader |
| `./stclone examples/vertex/grid.vert` | A rippling 3D grid of lines with the depth test, snake_case names (move the mouse to turn it) |
| `./stclone examples/vertex/trails/image.frag` | A vertex pass in Buffer B, its settings overridden on the `@bufferB` line, smeared into trails by Buffer A |
| `./stclone examples/terrain/image.frag` | Terrain raymarched from a 1024x1024 heightmap baked once into Buffer A, with the camera height eased from frame to frame in a 1x1 Buffer B (drag to look around) |
| `./stclone shader/iq_canyon.frag` | Shit version of iq's Canyon, using generated noise |

### Textures
`tools/gen_textures.py` regenerates the test textures in `shader/tex` (standard library only):
- `orient.png`: coloured quadrants, for checking that images aren't flipped
- `pixels8.png`: an 8x8 checkerboard with coloured corners, for seeing sampler options
- `noise256.png`: RGBA noise where `R(t) == G(t + (37, 17))`, as used by the common "3D noise from a 2D texture" trick
