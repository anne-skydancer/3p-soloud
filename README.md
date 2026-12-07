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
It reports device-start failure. (The channel-layout rejection this patch used to carry is replaced
by revision 6's position routing, below.)
Device-selection globals must only be changed with the backend stopped or
before initialization; the viewer serializes device restarts.

## Altered version (package revisions 6 and 7)

The library distributed by this package is an altered version of SoLoud, not the original
(zlib licence, clause 2: altered source versions must be plainly marked as such). The code hunks
added by revision 6 carry the comment `Vulkanstorm change (3p-soloud r6)`; the one-line
`#include` of `soloud_miniaudio_plan.h`, a header new in revision 6, has no comment of its own. The two earlier patches
(`miniaudio-bounded-mix.patch` and `miniaudio-device-selection.patch`, above) carry no in-source
marker; they are altered code too, and this README is their notice. Please do not report problems
with this build to the SoLoud authors.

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
Devices of up to 32 channels work.

A back pair is preferred to a side pair when a device has both. SoLoud's scatter buffer is static,
which is safe because the backend opens one device per process.

A blank device map is replaced by miniaudio's standard map for the channel count. For exactly 4
channels that map is FL FR FC BC, which is what Automatic (0) and any request other than 4 or 5
use. When the request is 4 (Quad) or 5 (4.1), a blank 4-channel map is read as FL FR BL BR (the
ALSA quad layout) instead.

Behaviour change from release 5: the requested channel count is no longer ignored. Release 5
always opened the device's own channel count; revision 6 chooses the layout from the request (a
request of 2 now gives Stereo even on a 5.1 device). The viewer must take revision 6 together with
its speaker-layout change, which passes the user's choice (0 = Automatic) to `Soloud::init`.

The plan type and function are declared in `src/backend/miniaudio/soloud_miniaudio_plan.h`, added by
the same patch and included by the backend and the tests.

## Package revision 7

`patches/miniaudio-speaker-layout.patch` (applied after the four above) adds a read-only accessor for
the speaker layout the MiniAudio backend opened, so the viewer can log it: the new header
`soloud_speaker_layout.h` (source `include/soloud_speaker_layout.h`, installed as
`include/soloud/soloud_speaker_layout.h`; plain types, no miniaudio include) declares
`SoLoud::SoloudSpeakerLayout` and `bool SoLoud::soloud_get_speaker_layout(SoloudSpeakerLayout *)`.
It returns false when no MiniAudio device is open (Null or NoSound backend, not initialised, after
deinit). The snapshot holds the requested count, the device channel count, the device channel map
(miniaudio `MA_CHANNEL_*` values) as the layout choice used it (a blank map is reported as the
standard map that replaced it) and SoLoud's channel count and route. A mutex guards the snapshot,
so the accessor may be called from any thread; the audio callback never touches it. The code hunks
carry the comment `Vulkanstorm change (3p-soloud r7)`; the two `#include "soloud_speaker_layout.h"`
lines (in `soloud_miniaudio.cpp` and `soloud_miniaudio_plan.h`) carry no comment of their own, and
this README is their notice. The patch also changes `soloud_miniaudio_plan.h` and moves r6's
blank-map block, unchanged, into the helper `soloud_miniaudio_used_map`. No behaviour of earlier
revisions changes.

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

The build fetches the pinned source, applies the patches, compiles the library,
runs the headless tests, and installs into `stage/`. The package
contains `lib/release/soloud.lib`, `include/soloud/`, license notices, and a
version record. MiniAudio, NoSound, and the offline Null backend are enabled.
Headers for unbuilt optional audio sources do not imply compiled support;
the compiled sources are core, WAV/WAV-stream decoders, and these backends.

Four headless tests run under CTest, without opening an audio device:
`soloud_callback_test` invokes the real MiniAudio callback for 2 to 12 and 32 device channels
(identity and scatter paths; per-channel values must arrive at the routed device speaker and
nowhere else) with 0, 1, 1,024, 1,025 and 32,769 frame requests, checking guard samples, silence
and routing; `soloud_layout_test` checks the layout choice for a table of requested counts and
device maps, with the full speaker vector of every channel (the owner's cases, back/side
substitution, mono, 7.1.4, blank maps); `soloud_mix_test` mixes on the Null backend at 3 and 5
channels, bit for bit for stereo and mono 2D voices, for 4, 6 and 8-channel sources into 3 and 5
outputs and 4 into 8, and checks that a positioned voice gives exactly 0 on the LFE at 3, 5, 6 and
8 channels. `soloud_speaker_layout_test` checks the layout accessor, its snapshot fill and the publish
and clear of the snapshot (a 5.1 map with 5 requested, blank and null maps, automatic, no device on the
Null backend). They do not qualify live device output or all viewer audio features.

Linux uses GCC/Clang, CMake 3.24+, Make, Git and autobuild, with the same build
commands. It produces position-independent `lib/release/libsoloud.a`; consumers
must link the platform thread and dynamic-loader libraries. CI builds linux64 on ubuntu-26.04,
linux64-lts in an ubuntu:24.04 container (its glibc requirement must stay at or below 2.39), and
windows64 on windows-2022, and runs the same headless tests before packaging.
Linux hardware playback and device switching remain unqualified.

Release publication and the viewer autobuild URL/hash entry must use the actual generated archive;
no speculative release URL is provided here.
