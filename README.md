# 3p-soloud

Standalone Windows x64 and Linux x64 autobuild dependency for Vulkanstorm. SoLoud is built
outside the viewer, using MSVC's dynamic release runtime (/MD). No external
SOLOUD_ROOT checkout is required by the viewer.

## Source and Patch

Upstream: https://github.com/jarikomppa/soloud

Pinned revision: `e82fd32c1f62183922f08c14c814a02b58db1873`.

`patches/miniaudio-bounded-mix.patch` is an adaptation of the callback fix in
the archival VulkanStorm revision `e26eeab374`,
`indra/soloud/src/backend/miniaudio/soloud_miniaudio.cpp`.
It splits device callbacks into at most 1,024 frames per mixer call, advancing
the output pointer by the interleaved channel count. This protects SoLoud's
bounded scratch buffers when a device requests a large multichannel buffer.
The distributed library is a modified upstream build.

`patches/miniaudio-device-selection.patch` preserves the archive's selected
output device, native sample rate/channel count, and 40 ms period request.
It rejects unsupported channel layouts and reports device-start failure.
Device-selection globals must only be changed with the backend stopped or
before initialization; the viewer serializes device restarts.

## Altered version (package revision 6)

The library distributed by this package is an altered version of SoLoud, not the original
(zlib licence, clause 2: altered source versions must be plainly marked as such). Every hunk the
patches change in SoLoud's sources carries the comment `Vulkanstorm change (3p-soloud r6)`, and
the two earlier patches above are changes of the same kind. Please do not report problems with
this build to the SoLoud authors.

Revision 6 adds two patches, applied after the two above:

`patches/soloud-lfe-layouts.patch` (core and Null backend) accepts 3 (2.1: FL FR LFE) and 5
(4.1: FL FR LFE BL BR) output channels, with speaker positions and mixing rules for 1, 2, 4, 6 and
8-channel sources written like the existing 6-channel ones (a stereo source gives the LFE
0.5 (L + R), mono goes to every channel, a 6 or 8-channel source keeps its LFE and folds its centre
into the fronts). 7 channels stay rejected. Positioned (3D) sounds now never reach the LFE, in every
layout that has one (upstream gave the null LFE vector full volume). It also fixes upstream's
"4 to 8" mixing rule, which used the pan volumes of channels 4 and 5 for channels 6 and 7.

`patches/miniaudio-position-routing.patch` (miniaudio backend) replaces the channel-count
rejection. The device is opened at its native rate and channel count, and its channel map is read.
The requested channel count passed to `Soloud::init` chooses SoLoud's layout: 0 is Automatic (the
largest of our layouts, 8, 6, 5, 4, 3, 2 or 1 channels, whose speakers the device has), and a value
R gives the largest layout with at most R channels that the device has (2.1 on a device without a
subwoofer gives Stereo, 4.1 gives Quad, 7.1 on a 5.1 device gives 5.1). A back pair and a side pair
stand in for each other in the 5.1, 4.1 and Quad layouts, and the speaker vector is set from the
position actually used. Each SoLoud channel is written to the device speaker at the same position;
device speakers SoLoud does not drive stay silent. miniaudio's own channel converter is not used.
Devices of up to 32 channels work. A blank device map is replaced by miniaudio's standard map for
the channel count.

`include/soloud/dr_mp3.h` is now installed. The library compiles dr_mp3 with `DR_MP3_FLOAT_OUTPUT`
and `DR_MP3_NO_STDIO`; code that includes the header must define the same two macros first.

The archive's hard-coded raw-audio capture path, volatile callback telemetry,
and scheduler changes are not imported. Viewer code must not reference the
archived telemetry symbols. Hardware playback and device switching still
require operator qualification.

## Build and Package

Prerequisites: Git, CMake 3.24+, Visual Studio 2022 C++ tools, Windows SDK,
and autobuild.

```powershell
autobuild build -A 64 -c release
autobuild package -A 64 -c release --archive-format tzst
```

The build fetches the pinned source, applies the patch, compiles the library,
runs the callback regression test, and installs into `stage/`. The package
contains `lib/release/soloud.lib`, `include/soloud/`, license notices, and a
version record. MiniAudio, NoSound, and the offline Null backend are enabled.
Headers for unbuilt optional audio sources do not imply compiled support;
the compiled sources are core, WAV/WAV-stream decoders, and these backends.

Three headless tests run under CTest, without opening an audio device:
`soloud_callback_test` invokes the real MiniAudio callback for 2 to 12 device channels (identity
and scatter paths) with 0, 1, 1,024, 1,025 and 32,769 frame requests, checking guard samples, silence
and routing; `soloud_layout_test` checks the layout choice for a table of requested counts and
device maps (the owner's cases, back/side substitution, mono, 7.1.4, blank maps);
`soloud_mix_test` mixes on the Null backend at 3 and 5 channels, bit for bit for stereo and mono
2D voices, and checks that a positioned voice gives exactly 0 on the LFE at 3, 5, 6 and 8
channels. They do not qualify live device output or all viewer audio features.

Linux uses GCC/Clang, CMake 3.24+, Make, Git and autobuild, with the same build
commands. It produces position-independent `lib/release/libsoloud.a`; consumers
must link the platform thread and dynamic-loader libraries. CI builds on ubuntu-latest (Ubuntu 24.04 at the time of writing,
glibc 2.39) and Windows 2022 and runs the same headless callback test before packaging.
Linux hardware playback and device switching remain unqualified.

Release publication and
the viewer autobuild URL/hash entry must use the actual generated archive;
no speculative release URL is provided here.
