# ☁️ Cloud Tracker

## 📊 Overview

| Status | Service | Running now | This month | Share | Cost status |
| --- | --- | --- | --- | --- | --- |
| ⚪ | 🔶 AWS EC2 | None, round7 ended by its timer and nothing runs on AWS until January | US$255.44 (Cost Explorer of 2026-12-17) plus round7 to its end | US$310 | 🟡 |
| ⚪ | 🔷 Azure | None, the VM is deallocated | US$0.20 (the disk, estimate) | US$10 | 🟢 |
| 🟢 | 🏠 Own Machines | The Mac, with the builds of the streams one at a time behind the lock | No cost | No cost | 🟢 |
| ⚪ | 📱 AWS Device Farm | None | About US$10.52 | Inside the AWS share, under the US$15 cap of the KB-425 round | 🟢 |
| 🟢 | 🟣 Scaleway | The M4 Mac haylen-batch-mac3 for the Apple checks of the round, and the M2 Mac haylen-batch-mac4, set up as a second Mac runner of the trains | About €32 for haylen-mac-1, about €4.50 for haylen-batch-mac2 and about €4 for haylen-batch-mac3 (estimate) | About US$30 more that the owner approved on 2026-12-09 | 🟢 |
| ⚪ | ⚙️ CI | Nothing runs |  Not measured | Public repository | 🟢 |

Last updated: 2026-12-18 12:15, when the runners of haylen-batch-mac4 came online

## 🏃 Running Now

### 🔶 AWS EC2

| Status | Session | Platform | Machine type | Market | Zone | Started | Ends at | What it runs | Price per hour | Cost so far |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ⚪ | None | | | | | | | | | |

### 🟣 Scaleway

| Status | Session | Platform | Machine type | Market | Zone | Started | Ends at | What it runs | Price per hour | Cost so far |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 🟢 | haylen-batch-mac3 | 🍎 macOS | M4-S Mac mini with 16 GB | Hourly, with a lease of at least 24 hours | fr-par-1 | 2026-12-15 13:35 | Its lease ended on 2026-12-16 13:35, and with the go of the owner on 2026-12-17 it stays on hourly billing as the Mac runner of the trains until the end of January 2027, while the coordinator watches the stock of Scaleway every 10 minutes to rent more Macs, since every zone shows none | The Apple checks of the cards in doing and testing on a Mac without virtualization, and two GitHub Actions runners with the label haylen-mac, which the repository variable HAYLEN_MAC_RUNNER sends the macOS jobs of the runs started by hand | About €0.16 (estimate) | Just started |
| 🟢 | haylen-batch-mac4 | 🍎 macOS | M2-M Mac mini | Hourly, with a lease of at least 24 hours | fr-par-1 | 2026-12-18 09:03 | Its lease ends on 2026-12-19 09:03, and the owner approved on 2026-12-18 to rent it as soon as Scaleway had stock | Two more GitHub Actions runners, haylen-mac4-a and haylen-mac4-b with the label haylen-mac, online since 2026-12-18 11:52, with Xcode 27.2 copied from haylen-batch-mac3 and the sudo and GUI login that the owner allowed for this machine only | Read from Scaleway when it is deleted | Just started |

### 🔷 Azure

| Status | Session | Platform | Machine type | Market | Region | Started | Ends at | What it runs | Price per hour | Cost so far |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ⚪ | None | | | | | | | | | |

### 🏠 Own Machines

| Status | Machine (by role) | Platform | Lock held | Started | What it runs | Free disk |
| --- | --- | --- | --- | --- | --- | --- |
| 🟢 | The Mac | 🍎 macOS | Yes, one build at a time | 2026-11-30 | The builds and checks of the streams before they land on main | 66 GB |
| 🟢 | Windows laptop | 🪟 Windows | Yes, one job at a time behind its own lock | 2026-12-07 | On for the Windows checks of the plugin contract, the GUI and the return combination | 80 GB |

### 📱 AWS Device Farm

| Status | Run | Platform | Devices (model and GPU) | Physical or virtual | Started | Job timeout | Tests | Device minutes | Cost so far |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ⚪ | None | | | | | | | | |

### ⚙️ CI

| Status | Run | Workflow | Ref | Started by | Started | Runners | Minutes | Result |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ⚪ | None | | | | | | | |

## 🧹 Open Cleanup Items

| Status | Found on | Service | What is left | Why | Removed on |
| --- | --- | --- | --- | --- | --- |
| 🟡 | 2026-12-15 | 🟣 Scaleway and ⚙️ CI | The repository variable HAYLEN_MAC_RUNNER and the runners haylen-mac3-a, haylen-mac3-b, haylen-mac4-a and haylen-mac4-b | The variable names the runners again since 2026-12-16 06:38 UTC, so the macOS jobs of the queued matrices run on the Mac. The coordinator removes the variable and then the runners before it deletes the Macs haylen-batch-mac3 and haylen-batch-mac4, and runs again on the image of GitHub any job left waiting for them | |

## 💰 Budget

Monthly limit: US$220 from 2026-11-30, and US$320 for 2026-12 with the US$100 that the owner added on 2026-12-14 for parallel Linux lines. Month: 2026-12. Days left in the month: 17.

| Cost status | Service | Share | Spent this month | Figure from | Left | Daily allowance | Projected month end |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 🟡 | 🔶 AWS EC2 | US$310 (Linux batches US$275, the cloud Mac US$30, the image US$5) | US$218.90 | Cost Explorer of 2026-12-15, with today not yet posted | US$91.10 | US$5.36 | About US$225 with the round of 2026-12-15 |
| 🟢 | 🔷 Azure | US$10 | US$0.20 (estimate) | The disk of the deallocated VM | US$9.80 | US$0.33 | US$5.90 |
| 🟢 | 📱 AWS Device Farm | US$0, any run needs a go | US$0 | | | | US$0 |
| 🟢 | ⚙️ CI | Public repository | Not measured | | | | |
| 🟢 | Cache bucket | Inside the shares above | Not measured | | | | |
| 🟢 | 🟣 Scaleway | Inside the cloud Mac share of AWS EC2 | About US$40 (estimate) | Hourly price × hours | | | About US$40, nothing runs |
| 🟡 | **Total** | US$320 | About US$259.10 | | About US$60.90 | US$3.58 | About US$265 with the round of 2026-12-15 |

## 🗓️ Planned

| Status | Batch | Service | Platforms | Jobs | Estimated duration | Estimated cost | Cost status | Planned for |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 🔵 | Prepared Linux image | 🔶 AWS EC2 | 🐧 Linux | A new prepared image with Clang, lld, LLVM and the runtime of the sanitizers of Clang, which the Linux builds of main need since KB-345, and the deletion of the old image and its snapshot | 30 min | US$1 | 🟢 | The next batch day |
| 🔵 | Full CI matrix | ⚙️ CI | Every platform of CI | main, once the streams of KB-363, KB-364, the physics sweep, the 3D renderer and KB-359 land | 1 to 2 h | Public repository | 🟢 | After those landings |
| 🔵 | Second train runner | 🟣 Scaleway | 🍎 macOS | A second Scaleway Mac, an M2-M or bigger, as a runner of the trains to the end of January, which the owner approved above the December limit on 2026-12-18 | Until the end of January | About €0.25 an hour (estimate) | 🟡 | As soon as Scaleway has stock |

Next cloud Mac day: not planned. Card KB-346 prepares it.

## 🧩 Platforms

| Status | Platform | Last checked (UTC) | Where it ran | Commit | Result | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 🟠 | 🐧 Linux | 2026-11-27 04:20 | batch3 | KB-055, nodes3d and animation3d heads | ✅ KB-055, ✅ nodes3d, ✅ animation3d, ❌ thread sanitizer on navigation3d | The navigation race is KB-352, and its fix runs in batch4 |
| 🟢 | 🪟 Windows | 2026-11-27 01:00 | Windows laptop | test-hygiene `6e09a22b7` | ✅ MSVC with warnings as errors, 3330 of 3330 | |
| 🟢 | 🍎 macOS | 2026-11-26 | The Mac | KB-055 | ✅ engine tests 3340, ✅ Metal GPU tests 115 | |
| ⚪ | 🍎 Mac Catalyst | | | | | Not checked since this tracker started |
| 🟢 | 🍎 iOS | 2026-11-26 | iOS simulator on the Mac | KB-055 | ✅ GPU tests 109 | |
| ⚪ | 🍎 iPadOS | | | | | Not checked since this tracker started |
| ⚪ | 🍎 tvOS | | | | | Not checked since this tracker started |
| ⚪ | 🍎 visionOS | | | | | Not checked since this tracker started |
| 🟢 | 🤖 Android | 2026-11-27 03:30 | batch3, the emulator image of CI | KB-055 `304b884d8` | ✅ GPU tests on Vulkan and OpenGL ES | |
| 🟢 | 🌐 Web | 2026-11-27 03:00 | batch3, headless browsers | KB-055 `304b884d8` | ✅ WebGPU and WebGL2, ✅ web SDK | |
| 🟢 | 🎮 GPU on Linux | 2026-11-27 03:00 | batch3, lavapipe and llvmpipe | KB-055 `304b884d8` | ✅ Vulkan, ✅ OpenGL | |
| 🟢 | 🎮 GPU on Windows | 2026-11-27 07:30 | Azure AMD V620, desktop session | KB-350 `fe7b5cf3c` | ✅ Direct3D 11 177, Direct3D 12 178, WARP 177 and 178, none failed | |

## 📜 Batch Log

| Status | Date (UTC) | Session | Service | Platforms | Machine or devices | Duration | Cost | Jobs and results | Cache hit rate | Deleted and proven |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 🟢 | 2026-12-17 08:30 | round7 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android | c8i.8xlarge on demand with a disk of 400 GB in us-east-1 | 1200 min | About US$34 (estimate) | ✅ the gates of the 3D render chain, the landing of the keyboard lift and GUI blocks, the web ready, the 3D web performance, the CarPlay and Android lines and the trains 2 and 3 | | ✅ the machine ended by its timer at 04:30, its key pair and security group were deleted and a listing by tag found nothing |
| 🟢 | 2026-12-15 22:20 | round6 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web | c8i.4xlarge on demand with a disk of 300 GB in us-east-1 | 611 min | About US$8.70 (estimate) | ✅ the GUI blocks line, the landing of the audio, Vulkan names, CarPlay and web bounds lines with 4517 engine tests and the web checks, the fix of the CPM path map (KB-657) with its failing base, and the Direct3D 12 group blur fix with 4512 engine tests | Compiler cache of the bucket | ✅ ended by its timer, its disk, security group and key pair deleted and proven |
| 🟢 | 2026-12-15 17:00 | round5 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android | c8i.4xlarge on demand with a disk of 300 GB in us-east-1 | 948 min | About US$13.40 (estimate) | ✅ the lines storage-buffers, kb425-final, android-car, apple-round-fixes, web-check-bounds, the 3D renderer and 3D gameplay lines and the web captures of the large text of the GUI tests | Compiler cache of the bucket | ✅ ended by its timer, its disk, security group and key pair deleted and proven |
| 🟢 | 2026-12-15 17:00 | kb425-farm | 📱 AWS Device Farm | 🤖 Android | Pixel 10 and Pixel 11 with Android 17, Pixel 9 and Galaxy S25 with Android 16, in three runs | About 61.9 metered device minutes | About US$10.52 | ✅ the keyboard of KB-425 is lost after a turn on real Android 17 Pixels as on the emulator, and now and then on an Android 16 Pixel with a slow redraw, so the defect belongs to Android | | ✅ every project of the round deleted with its uploads and runs, and the list of projects shows none of them |
| 🔴 | 2026-12-15 15:50 | round4 | 🔶 AWS EC2 | 🐧 Linux, 🤖 Android | c8i.4xlarge spot with a disk of 300 GB in us-east-1b | 61 min | About US$0.30 (estimate) | ❌ taken back by AWS in the middle of the lines kb425-final, android-car and apple-round-fixes, whose work restarts on round5 | Compiler cache of the bucket | ✅ its disk, security group and key pair deleted and proven |
| 🔴 | 2026-12-15 07:20 | round3 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.4xlarge spot with a disk of 300 GB in us-east-1b | 569 min | About US$2.85 (estimate) | ✅ the lines verify-3d, ssgi-3d, carplay and android-keyboard, then taken back by AWS near the end of its timer | Compiler cache of the bucket | ✅ its disk, security group and key pair deleted and proven |
| 🟢 | 2026-12-15 06:40 | round2 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android | c8i.4xlarge spot with a disk of 300 GB | 548 min | About US$2.70 (estimate) | ✅ the lines storage-buffers (the shader compiler with storage buffers, its 456 tests and 4504 engine tests with the new pin) and platform-fixes, both green | Compiler cache of the bucket | ✅ ended by its timer, its disk, security group and key pair deleted and proven |
| 🔴 | 2026-12-15 05:00 | round | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.4xlarge spot with a disk of 300 GB in us-east-1b | 129 min | US$0.65 (estimate) | ✅ the verification of the platform and tooling cards ran there, ❌ AWS took the spot machine back at 07:05 UTC while six lines shared it at a load near 50, so their unfinished runs start again on round3 | | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-15 05:16 | nomac-trial | 🍏 NoMac | 🍎 Apple | A cloud Mac of NoMac by the minute: a virtual Apple M5 Pro with 6 cores, 10 GB of memory, 68 GB free on its disk, macOS 26.6.2, Xcode 27.2 and only the iOS 27.2 simulator | 14 min | US$0.28 | ✅ the Apple SDK slice of the iOS simulator built from a fresh clone of main without the compiler cache in 605 seconds, the trial that the owner asked for with US$20 of prepaid credit | No cache | ✅ stopped, its list of sessions shows nothing running and nothing reserved |
| 🟢 | 2026-12-14 22:40 | fix | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge spot with a disk of 300 GB in us-east-1d | 39 min | US$0.40 (estimate) | ✅ the joined 3D and stage lines passed the 4499 engine tests and the whole test project in three shards, after their fixes of the overlays of the 3D node tests and of the stale compiled ground shader of the 3D stage | | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-14 10:40 | dev | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot with a disk of 300 GB in us-east-1b | 176 min | US$1.80 (estimate) | ✅ the lines of the 3D landing and the stage built and tested their fixes, ❌ AWS took the spot machine back at 13:36 UTC while the proof of the WebGL2 frames fix and the Linux SDK of the editor check fix still built, so the full matrix of CI gates both fixes | | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-11 05:45 | streams2 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.8xlarge spot with a disk of 300 GB | 241 min | US$2.60 (estimate) | ✅ 73 steps of the nine rebased stream branches passed and none failed: every commit alone, GCC, both sanitizers, Vulkan, OpenGL, WebGPU, WebGL2, the test project and the Android GPU tests, while the Android GPU tests and GCC of the head of the glass line had not run yet when the owner stopped the night's work | 82.8 % | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-11 04:05 | streams | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 80 min | US$0.80 (estimate) | ✅ 38 steps of the rebased stream branches, among them the heads of the noise and water lines on every GPU device and browser, ❌ the disk of 120 GB filled once three more lines joined the machine, so every later build stopped and the steps run again on streams2 with a disk of 300 GB, and the WebGPU of the head of the nodes line ran out of time in three tests under the load, which a card follows | | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-09 23:51 | haylen-batch-mac2 | 🟣 Scaleway | 🍎 macOS 27 | M2-M hourly | About 25 hours | About €4.50 (estimate) | ✅ two self-hosted runners for the macOS jobs of the matrices of the picking and test menu line, the 3D port line and main, all green, deleted once the matrix of main ended, with the repository variable and both runners removed first | | ✅ deleted, no server left, no runner and no variable left |
| 🟢 | 2026-12-10 21:20 | land6 | 🔶 AWS EC2 | 🤖 Android, 🎮 GPU | c8i.8xlarge spot in us-east-1b | 12 min | US$0.12 (estimate) | ✅ the whole GPU suite of Android passed on the emulator of CI with the final head of the 3D port line, which draws without shadows on that driver, ❌ the second run was lost when AWS took the spot machine back | | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-10 19:45 | hang | 🔶 AWS EC2 | 🤖 Android, 🎮 GPU | c8i.8xlarge spot in us-east-1c, since the other zones had no spot capacity | 34 min | US$0.35 (estimate) | ✅ the four probes placed the hang of the shadow filter test after the draws of the point light, ❌ the head with the driver entry still draws black shadows on the OpenGL ES of the emulator of CI, which the line investigates | 96.5 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-10 13:05 | probes | 🔶 AWS EC2 | 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 16 min | US$0.18 (estimate) | ✅ the shadows of 3D draw right on the OpenGL ES of the emulator of CI once the searches no longer read the atlas through a second sampler, which names the cause, while the size of the block of tiles does not matter, ❌ the emulator stops answering in the shadow filter test on all three heads, a second defect that the line splits next | 99.9 % | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-10 12:20 | facing4 | 🔶 AWS EC2 | 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 9 min | US$0.10 (estimate) | ✅ the lighting tests of 3D pass on the OpenGL ES of the emulator of CI with the facing carried by the vertex stage, ❌ the shadows of 3D read black on that driver and the device went offline during the shadow filter tests, which the line investigates | 99.7 % | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-10 11:40 | facing3 | 🔶 AWS EC2 | 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 10 min | US$0.12 (estimate) | ✅ the emulator of CI ran the whole GPU suite with the facing fix, ❌ 53 tests of OpenGL ES, since the uniform the fix added to the lit fragment stages pushed them past the uniform vectors of the driver, which shows that those stages already sit near the limit, so the line fixes both | 100.0 % | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-10 11:20 | facing2 | 🔶 AWS EC2 | 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 13 min | US$0.15 (estimate) | ✅ without the facing fix, the 14 lighting tests of 3D fail on the OpenGL ES of the emulator of CI as in the matrix, ❌ the emulator went offline during the shadow filter tests, and the run with the fix could not install over the test app that the dead run left, a defect of the tooling that the line fixes, so the fix runs again alone on facing3 | | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-10 11:04 | facing | 🔶 AWS EC2 | 🤖 Android | c8i.8xlarge spot | 8 min | US$0.10 (estimate) | ❌ the launch stopped when SSH refused the machine after too many keys of the agent, fixed by offering only the key of the session, then the machine was deleted and launched again as facing2 | | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-09 18:20 | gates9 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge on demand | 287 min | US$7.20 (estimate) | ✅ the renderer port with clang and both sanitizers, ✅ the contact shadows on Vulkan, OpenGL, WebGPU, WebGL2 and GCC, ✅ the dimension menu with the test project, ✅ every GUI block alone and the GUI head with every step, ❌ GCC on the netfix commit alone, a shadowed name fixed in the line, ✅ the picking line with every commit alone, the test project, GPU devices, browsers, GCC and both sanitizers, ✅ the 3D joints and vehicles line with every commit alone, GCC and the new golden hash on Linux and the web, ✅ the gizmo line with every commit alone, GPU devices, browsers, GCC and both sanitizers, ✅ the node tests with the test project, ❌ the stage line on a missing designated initializer that only Linux clang raises, fixed in the line, and the first round of the GUI and picking sanitizers on a full disk, which passed when run again | Not reported | ✅ terminated at 23:03, no instance, volume, group or key left |
| 🟢 | 2026-12-09 03:07 | renderer3d-gate | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge on demand | 421 min | US$5.96 (estimate) | ✅ the six commits of the second 3D renderer block gated, ✅ the four commits of the port block each alone with clang and GCC, ✅ the head on Vulkan, OpenGL, WebGPU and WebGL2, the headless shards, the address sanitizer (4292) and the thread sanitizer (4293, one timeout under the load of the capture lanes passed alone), ✅ 644 capture pairs on four APIs, ✅ the contact shadows commit built with its engine tests and the shadow GPU tests on Vulkan and OpenGL, its full gate left for the next machine | Not reported | ✅ terminated at 10:08, no instance, volume, group or key left |
| 🟢 | 2026-12-09 07:17 | gui7 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge on demand | 164 min | US$4.65 (estimate) | ✅ GUI blocks 7, 8 and 9 alone with clang and warnings as errors, ✅ the head with clang, GCC, WebGPU, WebGL2, the address sanitizer, format and pytest, ✅ the thread sanitizer once a fixture keeps its refused port bound (its own commit), ✅ the headless test project in three shards at block 9 and at the head, ✅ the captures of two base runs and of every block | Not reported | ✅ terminated at 10:00, no instance, volume, group or key left |
| 🟢 | 2026-12-09 07:02 | gui6 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge on demand | 534 min | US$7.60 (estimate) | ✅ every GUI block from 7 to 13 alone with clang, ✅ Vulkan, OpenGL, Android GPU and the address sanitizer on the head, ❌ WebGPU, WebGL2 and GCC on three warnings of the chain, fixed in their blocks for the next gate, ✅ the captures of block 10 | Not reported | ✅ terminated, no instance, volume, group or key left |
| 🟢 | 2026-12-09 02:32 | renderer3d-dev | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge on demand | 691 min | US$19.60 (estimate) | ✅ every commit of the second 3D renderer block alone with clang and GCC, ✅ the last commit with Vulkan, OpenGL, WebGPU, WebGL2, AddressSanitizer, ThreadSanitizer and the test project, ✅ the web captures of the new 3D tests | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 23:59 | gui4 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge on demand | 205 min | US$2.90 (estimate) | ✅ the gates of GUI block 6 with clang, Vulkan and OpenGL, ✅ the captures of blocks 6 and of the fix of the premultiplied fades | Not reported | ✅ terminated, no instance or volume left |
| 🟢 | 2026-12-08 19:23 | gui5 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge on demand | 61 min | US$0.90 (estimate) | ✅ the gates of GUI block 4 with clang, GCC, AddressSanitizer and ThreadSanitizer | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 19:17 | world3d | 🔶 AWS EC2 | 🐧 Linux, 🎮 GPU | c8i.8xlarge on demand | 56 min | US$1.60 (estimate) | ✅ the landing gate of the world 3D block: each of its four commits alone with format, pytest and clang, and the last with Vulkan, OpenGL, GCC, AddressSanitizer and ThreadSanitizer, all with the new shader compiler built on the machine | 17.8 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 17:48 | demos3d-diag2 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge on demand | 38 min | US$0.55 (estimate) | ✅ each new commit of the 3D demos line alone: the motion fix, the references and the float readback with clang, Vulkan, OpenGL, WebGPU and WebGL2, the effects fix with Vulkan and OpenGL and the link fix with WebGPU | Not reported | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-08 | gui3 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge spot | 58 min | US$0.30 (estimate) | ❌ AWS took the spot machine back during the first build of GUI blocks 4, 6 and 7, which go on the on-demand gui4 | Not reported | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-08 17:05 | demos3d-diag | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.4xlarge spot | 130 min | US$0.65 (estimate) | ✅ the root causes of the failing references of the 3D demos line, and on its tip clang, format, pytest, Vulkan and OpenGL with every reference, WebGPU, WebGL2, the web checks and the Android GPU tests, ❌ AWS took the spot machine back before the steps of each new commit alone, which an on-demand machine runs | Not reported | ✅ terminated, no volume, group, key or spot request left |
| 🔴 | 2026-12-08 | gui2 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge spot | 256 min | US$1.30 (estimate) | ✅ the build and test rounds of GUI block 3, ❌ AWS took the spot machine back before the rounds of blocks 4, 6 and 7, which go on gui3 | Not reported | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-08 | demos3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 82 min | US$0.83 (estimate) | ✅ round 3 of the 3D demos line: the 15 commits each alone with clang, the test project at five commits, GCC and AddressSanitizer on the tip, ❌ the alpha mask reference on Vulkan and OpenGL, the second frame of the screen reflections on OpenGL and TAA and screen reflections on the web, which a diagnostic machine fixes at the root, and the last tip steps, which stopped when the disk filled | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 | world3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.4xlarge on demand | 246 min | US$3.50 (estimate) | ✅ gates 5 to 9 of the world 3D block, the last two on its merge with the 3D renderer line: format, the contract check, clang, GCC, both sanitizers, Vulkan, OpenGL, WebGPU, WebGL2, the Android GPU tests, the test project in shards and the web captures before and after | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 15:05 | renderer3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge on demand | 40 min | US$0.57 (estimate) | ✅ the gate of the 3D renderer block rebased on the plugin contract: clang, Vulkan, OpenGL, the test project, GCC, AddressSanitizer, ThreadSanitizer, WebGPU and WebGL2 | Not reported | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-08 14:10 | demos3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 77 min | US$0.80 (estimate) | ✅ round 2 of the 3D demos line: the docs and test organization commits alone, the test project in three shards and the web checks, ❌ every build from the reference images commit on, since an OpenGL device test still built a readback without its new layout argument, fixed in the line, which runs a short batch again | 81.2 % | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-08 | world3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.4xlarge spot | 140 min | US$0.70 (estimate) | ✅ the build and test rounds of the world 3D block, with the golden hash of the deterministic physics pinned on Linux x64 and the physics benchmark, ❌ AWS took the spot machine back before the last gates, which run again on an on-demand machine | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 10:52 | renderer3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 55 min | US$0.60 (estimate) | ✅ the 3D renderer block of camera controls, primitives, mesh tools, occluders, levels of detail, camera effects and picking with clang, GCC without a warning, AddressSanitizer, ThreadSanitizer after the fix of a race of the levels of detail, Vulkan, OpenGL, the test project in 16 shards, WebGPU and WebGL2 | 97.5 % | ✅ terminated, no volume, group, key or spot request left |
| 🔴 | 2026-12-08 | demos3d | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 71 min | US$0.75 (estimate) | ✅ the first 5 commits of the 3D demos line each alone with clang, the tip with GCC, AddressSanitizer, ThreadSanitizer, Vulkan, OpenGL, WebGPU, WebGL2, the web checks and the Linux SDK, ❌ the test project in one run, which outgrew the bound of frames once the stress category joined it, so the batch runner now runs it in the shards of CI | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-08 | contract3 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand, since the spot quota was exceeded | 29 min | US$0.75 (estimate) | ✅ blocks 3 and 4 of the plugin contract after the rename of the shadowed member, each commit alone with clang (3988 and 4000 tests) and GCC without a warning | Not reported | ✅ terminated, no volume, group, key or spot request left |
| 🔴 | 2026-12-08 | contract3 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android | c8i.8xlarge spot | 49 min | US$0.50 (estimate) | ✅ blocks 3 and 4 of the plugin contract with clang, AddressSanitizer, ThreadSanitizer, the test project, the web checks and the Android libraries, ❌ GCC on both commits, since a new member of the plugin class shadowed parameters of two plugins, fixed in the line, which runs GCC again on a new machine | Not reported | ✅ terminated, no volume, group, key or spot request left |
| 🟢 | 2026-12-07 20:21 | gui1 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android, 🎮 GPU | c8i.8xlarge spot | 175 min | US$1.75 (estimate) | ✅ GUI blocks 1, 2 and 12 with the fixes of the masks of world canvases and the Metal libraries of the simulators, each commit alone, GCC, AddressSanitizer, ThreadSanitizer, Vulkan, OpenGL, WebGPU, WebGL2, the web checks, the test project, the Android GPU tests and the text benchmark | Not reported | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-07 20:45 | contract2 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🤖 Android | c8i.8xlarge on-demand, since the spot quota was held by the machines of the batch and gui1 | 97 min | US$2.45 (estimate) | ✅ block 2 of the plugin contract with clang (3922 tests), GCC, AddressSanitizer and ThreadSanitizer, the test project on the headless player, the web checks and the Android libraries with their GPU tests on the emulator, after fixes for a warning of the Clang of Linux, a shadowed member under GCC and a test that compared printed lines | 56.4 % | ✅ terminated, no volume, group, key or spot request left |
| 🔴 | 2026-12-07 20:16 | contract2 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge spot, then a second launch stopped during setup | 11 min and 1 min | US$0.15 (estimate) | ❌ every job of block 2 of the plugin contract stopped at the build on a warning that only the Clang of Linux raises, fixed in the line, which runs again on a new machine | | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-07 15:55 | dec7b | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 68 min | US$0.70 (estimate) | ✅ the engine fixes KB-449 to KB-454 on the repinned main, each commit alone, the block with clang, AddressSanitizer, the web checks, the test project, format and pytest, and the block with GCC | 87.0 % | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-07 11:10 | dec7 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 8 min | US$0.15 (estimate) | ✅ format and pytest of the engine fixes, ❌ every build stopped at configure, since the rebuilt release of the shader compiler no longer matches the pin of main, which the 3D line repins, so the batch runs again after it lands | | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-07 10:22 | g3d-line | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 38 min | US$0.40 (estimate) | ✅ the 3D line of transparency, transmission and binary shader packages, its head with clang, GCC, AddressSanitizer, ThreadSanitizer, Vulkan, OpenGL, WebGL2 and WebGPU, and its two first commits alone | 74.2 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 23:36 | haylen-mac-1 | 🟣 Scaleway | 🍎 macOS 27 with Xcode 27 | M4-M hourly | About 4 days and 16 hours | About €32 (estimate) | ✅ two self-hosted runners for the macOS builds of the runs started by hand and the Apple checks of the streams, deleted on 2026-12-04 at the owner's word once nothing more was planned, with the repository variable and both runners removed first | | ✅ deleted, no server left, no runner and no variable left |
| 🟢 | 2026-12-04 03:01 | batch34 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.16xlarge spot | 36 min | US$0.85 (estimate) | ✅ the second 3D line, its 8 commits each alone with clang, GCC, AddressSanitizer, ThreadSanitizer, Vulkan, OpenGL, WebGL2 and WebGPU, with the toolchain that the run script now installs | 96.3 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-03 14:33 | batch33 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 75 min | US$0.90 (estimate) | ✅ the 3D line of the color pipeline and the effects of the screen, its 7 commits each alone with clang, GCC, AddressSanitizer, Vulkan, OpenGL, WebGL2 and WebGPU, and ❌ ThreadSanitizer stopped on the audio tap test, which no change of the line touches and which card KB-428 follows | 20.1 % | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-12-03 14:08 | batch32 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.8xlarge spot | 17 min | US$0.20 (estimate) | ❌ the 3D line stopped before its clang steps, since the image lacks LLVM, now installed by the run script and by the setup of the next image, and ✅ GCC, WebGL2 and WebGPU of the head passed | 25.4 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-02 04:12 | batch31 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web, 🎮 GPU | c8i.16xlarge on-demand, root disk grown from 120 to 400 GB | About 390 min | US$19.50 (estimate) | ✅ the physics landing series, its 21 commits each alone with clang, GCC, both sanitizers, the fuzzers, the headless test project, format and pytest, ✅ the 3D line, its 8 newest commits alone, GCC, both sanitizers, Vulkan, OpenGL, WebGL2 and WebGPU three times on 4 cores without the hang that the commit before the fix showed, after first rounds lost to a missing lld in the image, an old pin of the shader compiler and a full disk | Shared server of sccache | ✅ terminated by its timer, its group and key deleted, no instance, volume, group or key left |
| 🟢 | 2026-12-01 16:32 | batch30 | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web | c8i.4xlarge on-demand | 87 min | US$1.23 (estimate) | The WebGL2 checks of the 3D renderer in each browser and graphics backend, whose results the renderer stream reads | 6.7 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-01 10:54 | batch29 | 🔶 AWS EC2 | 🐧 Linux | c8i.4xlarge on-demand | 361 min | US$5.10 (estimate) | ✅ the job system fix alone, 10000 runs of its test under load without a failure, then its crowded load run until its timer | Shared server of sccache | ✅ terminated by its timer, no volume, group or key left |
| 🟠 | 2026-12-01 10:14 | batch28 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 342 min | US$8.55 (estimate) | ❌ the 3D physics line stopped on a silent trap of the checks of Jolt, fixed in the line, where every rule that Jolt checks is enforced and a failed check is logged | 10.3 % | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-12-01 10:10 | batch27 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 100 min | US$2.50 (estimate) | ❌ six commits of the 3D renderer after its line, the failures fixed in the line before it landed | 20.7 % | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-12-01 08:56 | batch26 | 🔶 AWS EC2 | 🐧 Linux | c8i.4xlarge on-demand | 119 min | US$1.69 (estimate) | ❌ the job system fix under load, whose test gate had a time bound, fixed with a gate that sleeps and opens on every way out | 32.7 % | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-12-01 07:51 | batch25 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 154 min | US$3.85 (estimate) | ❌ the rebased 3D renderer line, the failures fixed in the line before it landed | 25.2 % | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-12-01 03:02 | batch22 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 650 min | US$16.25 (estimate) | ✅ the job system fix with clang under load, ❌ GCC and the thread sanitizer stopped on a race for the lock of apt, run again with a wait for the lock | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-12-01 02:21 | batch19 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 369 min | US$9.23 (estimate) | ❌ the 3D lights, materials and shadows, the failures fixed in the renderer line before it landed | 13.6 % | ✅ terminated by its timer, its group and key deleted on 2026-12-07, no volume, group or key left |
| 🟢 | 2026-12-01 05:17 | batch24 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 190 min | US$4.75 (estimate) | ✅ the weighted resolve of the 3D renderer, every commit with clang and GCC and both sanitizers, ❌ two OpenGL tests that still refused multisampled textures, fixed in the line, ❌ the tooling head on a machine folder in the template object, fixed | Shared server of sccache | ✅ terminated by its controller, no volume, group or key left |
| 🔴 | 2026-12-01 05:00 | batch23 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 34 min | US$0.85 (estimate) | ❌ the soft bodies of the 3D physics do not compile, a header of Jolt included inside a namespace, which the physics stream fixes | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-12-01 02:55 | batch21 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 139 min | US$3.50 (estimate) | ❌ `LinkJobsTest.LinksRunInThePoolOfLinks` of the tooling stream, ❌ the glTF fuzzer of the physics stops on a trap without its input, ❌ the soft bodies do not compile, each one sent to its stream | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-01 02:35 | batch20 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 43 min | US$1.10 (estimate) | ✅ the 2D buffer growth fix under load (800 runs of the stats test), ✅ both sanitizers | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-01 01:00 | batch17 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 170 min | US$4.25 (estimate) | ✅ the AI navigation and senses with clang, both sanitizers and the test project, ❌ one sign conversion of GCC, fixed, after which every commit passed GCC | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 23:20 | batch15 | 🔶 AWS EC2 | 🐧 Linux | c8i.4xlarge on-demand | 353 min | US$4.40 (estimate) | ✅ the proof under load that main fails the warm job system tests (KB-409) | Not measured | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-01 03:00 | batch14 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 279 min | US$7.00 (estimate) | ✅ the 3D renderer line commit by commit with clang and GCC, failing only on the load flakes that KB-409 and KB-412 fix, ✅ the physics and KB-405 bundles, which found the Chrome flags of WebGPU on Linux | 11.0 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-01 02:10 | batch18 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 90 min | US$2.25 (estimate) | ✅ the trace and video fixes under load, ✅ both sanitizers, ✅ the stack diagnosis of the stats overlay | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-12-01 00:58 | batch16 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 47 min | US$1.20 (estimate) | ✅ the 3D renderer core with clang, GCC, both sanitizers, Vulkan, OpenGL, WebGPU and WebGL2, the test project shard, format and pytest, ❌ the web checks, which main fails too (KB-405) | 17.9 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 22:38 | batch13 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 208 min | US$5.20 (estimate) | ✅ the twelve commits of the 3D renderer line with clang and GCC after reruns of three downloads, ✅ both sanitizers, Vulkan, OpenGL and WebGPU tests, ❌ the web error screen check on WebGPU, which main fails too (KB-405), ✅ the MSVC fix on main with clang and GCC | Shared server of sccache | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 21:19 | batch7 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 680 min | US$17.00 (estimate) | ✅ the fixes of main, KB-355, KB-362, KB-359, the test port, the vehicles of KB-174 and the 3D renderer up to B6, whose findings reached their streams | Shared server of sccache | ✅ terminated by its timer and deleted, no volume, group or key left |
| 🟢 | 2026-11-30 18:48 | batch8 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 516 min | US$12.90 (estimate) | ✅ KB-364 with its race fix, ✅ KB-363 in two bundles, ✅ the animation3d components, ✅ the thread sanitizer runs with GCC of the physics sweep, the renderer and the animation, ✅ the Linux gates of the fixes of the Windows test environment and of the object paths check | 10 % | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 18:25 | windows-laptop-graphics3d | 🏠 Own Machines | 🪟 Windows, 🎮 GPU | The Windows laptop, NVIDIA MX110 | About 6 h | US$0 | ✅ the six commits of the 3D renderer with MSVC and no failure of their own, ✅ Direct3D 11 and 12 on the GPU and on WARP, ✅ the fix of the Windows environment of the tests, 3510 of 3510, which removed the 11 failures of main | Local cache | not needed |
| 🟢 | 2026-11-30 13:59 | batch12 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 15 min | US$0.40 (estimate) | KB-345 and KB-347, the failed groups: ✅ the SDK, both Release apps with the paths check of what ships and their symbols, the shared cache with no miss in the build | No cache by design | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 13:53 | batch10 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 179 min | US$4.50 (estimate) | The physics3d sweep: ✅ twelve commits with clang and GCC, the address sanitizer, the web, format, pytest and the fuzzers, ❌ only the thread sanitizer link of Clang that main has, which KB-345 fixes, so its check runs with GCC on batch8 | 10.4 % | ✅ terminated, no volume, group or key left |
| 🟠 | 2026-11-30 13:38 | batch11 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 94 min | US$2.35 (estimate) | KB-345 and KB-347: ✅ identical objects in three trees, both sanitizers, Release, every link measurement with the thread sanitizer, the debuggers, the SDK and the regressions, ❌ the debug file of the starter names the SDK folder, 302 misses of the shared cache | No cache by design | ✅ terminated, no volume, group or key left |
| 🟢 | 2026-11-30 11:56 | windows-kb355-shared | 🔷 Azure | 🪟 Windows, 🎮 GPU | Standard_NG8ads_V620_v1 | 100 min over two starts | US$1.07 (estimate) | ✅ KB-355 under MSVC: main leaked the folder of the first tree 11 times, the head none, 3417 tests on the head and on its first commit, ❌ one Vulkan swapchain test over SSH without a desktop, now KB-406 | 95.4 % | ✅ deallocated, no public IP or rule |
| 🟠 | 2026-11-30 11:44 | batch9 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 86 min | US$2.15 (estimate) | KB-345 and KB-347: ✅ both commits with clang and GCC, the head tests, the link measurements with lld, GNU ld and bfd, the debuggers, the SDK, the apps and both regressions, ❌ the thread sanitizer runtime that the tests do not find, the object path test, 17 objects that differ between folders and 683 misses of the shared cache | No cache by design | ✅ terminated, no volume, group or key left |
| 🔴 | 2026-11-27 11:42 | batch5b | 🔶 AWS EC2 | 🐧 Linux, 🌐 Web | c8i.8xlarge on-demand | 6 h 8 min | US$9.20 (estimate) | Stopped at the owner's request before the remaining results were collected | | ✅ terminated, no tagged resources left |
| 🔴 | 2026-11-27 11:42 | batch6 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge on-demand | 5 h 41 min | US$8.53 (estimate) | Stopped at the owner's request before the remaining results were collected | | ✅ terminated, no tagged resources left |
| 🔴 | 2026-11-27 11:39 | windows-kb355-shared | 🔷 Azure | 🪟 Windows, 🎮 GPU | Standard_NG8ads_V620_v1 | 3 h 49 min at most | US$2.42 (maximum estimate) | Stopped at the owner's request before results were collected | | ✅ deallocated, no session IP or rule |
| 🟢 | 2026-11-27 07:30 | windows-kb355-kb350 | 🔷 Azure | 🪟 Windows, 🎮 GPU | Standard_NG8ads_V620_v1 | 97 min over five starts | US$1.05 (estimate) | ✅ KB-355 MSVC with warnings as errors, 3417 tests, paths only of the new folder, ✅ KB-350 Direct3D 11 and 12 on the GPU and WARP with its regression, ✅ KB-356 fix five of five, while main never failed in five runs | 96.1 % | ✅ deallocated, IP and rule removed |
| 🟢 | 2026-11-27 05:30 | windows-varn-repin | 🔷 Azure | 🪟 Windows, 🎮 GPU | Standard_NG8ads_V620_v1 | 55 min over four starts | US$0.60 (estimate) | ✅ gpu-build with the Varn package cache, ✅ Direct3D 11, ✅ Direct3D 12, ✅ Vulkan, ✅ OpenGL, ✅ WARP | | ✅ deallocated, IP and rule removed |
| 🔴 | 2026-11-27 05:40 | batch5 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge spot | 10 min, reclaimed by AWS | US$0.11 (estimate) | ⏳ lost: physics3d and the animation3d node components, rerun on demand in batch5b | | ✅ |
| 🔴 | 2026-11-27 04:16 | batch4 | 🔶 AWS EC2 | 🐧 Linux | c8i.8xlarge spot | 65 min, reclaimed by AWS | US$0.73 (estimate) | ✅ physics3d commits 1 to 7 (clang and gcc), ❌ navigation3d: its new regression test fails on all 32 bakes (clang, gcc, asan), ⏳ lost: physics3d commit 8 and heads, navigation3d tsan, animation3d node components | | ✅ |
| 🟠 | 2026-11-27 05:10 | windows-kb055-2 | 🔷 Azure | 🪟 Windows, 🎮 GPU | Standard_NG8ads_V620_v1 | 25 min | US$0.27 (estimate) | ✅ GpuSurfaceTest.ReadsTheInputOfAFrameBehindOneFrameAtMost on Direct3D 11, Direct3D 12, WARP, Vulkan and OpenGL, ❌ 11 reference scenes per API (a cached object with another job's data path, KB-355), ❌ one OpenGL readback on the first run after boot (KB-356) | | ✅ deallocated, IP and rule removed |
| 🟢 | 2026-11-27 04:33 | windows-diagnosis | 🔷 Azure | 🪟 Windows | Standard_NG8ads_V620_v1 | 10 min | US$0.11 (estimate) | ✅ Diagnosis: the prebuilt OpenSSL package of Varn is not found by `find_package` under MSVC (KB-354), proven with a probe project | | ✅ deallocated, IP and rule removed |
| 🔴 | 2026-11-27 04:25 | windows-kb055 | 🔷 Azure | 🪟 Windows, 🎮 GPU | Standard_NG8ads_V620_v1 | 4 min, plus an earlier start whose bundle upload failed | US$0.30 (estimate) | ❌ KB-055 gpu-build: configure found no OpenSSL crypto library in the package cache, so no test ran | | ✅ deallocated, IP and rule removed |
| 🟠 | 2026-11-27 01:32 | batch3 | 🔶 AWS EC2 | 🐧 Linux, 🤖 Android, 🌐 Web, 🎮 GPU | c8i.8xlarge on-demand, because the spot quota was full | 168 min | US$4.20 (estimate) | ✅ KB-055, ✅ nodes3d, ✅ test-hygiene (short), ❌ animation3d head TSan (the navigation race, KB-352), ❌ old physics3d bundle (three defects, fixed for batch4) | 39 % | ✅ |
| 🟢 | 2026-11-27 00:00 | laptop-hygiene | 🏠 Own Machines | 🪟 Windows | Windows laptop | 56 min | US$0 | ✅ test-hygiene `6e09a22b7`, MSVC, 3330 of 3330 | | not needed |
| 🔴 | 2026-11-26 22:10 | batch2 | 🔶 AWS EC2 | 🐧 Linux, 🤖 Android | c8i.8xlarge spot | 200 min | US$2.20 (estimate) | ✅ test-hygiene, ✅ KB-051 OpenGL ES layers, ❌ physics3d, ❌ animation3d, ❌ nodes3d (a script path error), four attached runs lost when the machine was deleted under them | 10 % | ✅ |
| 🟢 | 2026-11-26 22:00 | laptop-kb055 | 🏠 Own Machines | 🪟 Windows, 🎮 GPU | Windows laptop | 56 min | US$0 | ✅ KB-055 MSVC 3339 of 3339, ✅ Direct3D 11 and 12 on three GPUs | | not needed |

## 🗄️ Persistent Resources

| Status | Service | Resource | Kind | Region | Why it is kept | Monthly cost |
| --- | --- | --- | --- | --- | --- | --- |
| ⚪ | 🔶 AWS EC2 | haylen-batch-linux-20261126-2037 and its snapshot | Prepared image | us-east-1 | The Linux batch machines start warm from it | US$1 |
| ⚪ | 🔷 Azure | haylen-batch-windows with its OS disk, NIC, NSG and VNet | Deallocated VM | eastus2 | The Windows GPU batch machine with its toolchains | US$5.90 (the disk) |
| ⚪ | Cache bucket | haylen-ci on Cloudflare R2 | Bucket | ENAM | The compiler cache and the dependency caches, objects expire after 30 days | Storage plus operations |

## 📏 Quotas

| Status | Service | Quota (family and region) | Current limit | Needed by the plan | Request filed on |
| --- | --- | --- | --- | --- | --- |
| 🟡 | 🔶 AWS EC2 | All Standard Spot Instance Requests, us-east-1 | 64 vCPU | 128 vCPU, the four code lines of 2026-12-08 at once, so the lines past the second run on-demand until it grows | 2026-11-27, granted for 64, and 2026-12-08 for 128, pending
| 🟢 | 🔶 AWS EC2 | Running On-Demand Standard instances, us-east-1 | 1848 vCPU | 32 vCPU | |
| 🟢 | 🔶 AWS EC2 | Mac dedicated hosts, mac-m4, us-east-1 | 1 host | 1 host, one day a month | 2026-11-26, granted |
| 🟢 | 🔷 Azure | StandardNGADSV620v1Family, eastus2 | 8 vCPU | 8 vCPU, one VM | |

## ⏱️ Measured Durations

| Platform | Kind of job | Machine or service | Duration | Measured on |
| --- | --- | --- | --- | --- |
| 🐧 Linux | One commit with clang and GCC, `haylen test` from a fresh tree | c8i.8xlarge shared by 4 jobs | 30 to 35 min | 2026-11-27 |
| 🐧 Linux | A 2-commit stream with GPU tests, the web SDK and the Android emulator | c8i.8xlarge shared by 4 jobs | 2 h | 2026-11-27 |
| 🐧 Linux | A 4-commit stream with both sanitizers, the web SDK and a benchmark | c8i.8xlarge shared by 4 jobs | 2 h 45 min | 2026-11-27 |
| 🐧 Linux | Short hygiene run (the head with clang, GCC and a diagnostic) | c8i.8xlarge shared | 43 min | 2026-11-27 |
| 🪟 Windows | Cold `haylen test` with MSVC | Windows laptop | 56 min | 2026-11-26 |
| 🍎 macOS | A fresh tree with the remote cache | The Mac, 4 jobs | 21 to 25 min | 2026-11-26 |

## 📋 Rules

- **Layout:** The title `# ☁️ Cloud Tracker` and the 📊 Overview, the summary of each service, open the file. Nothing sits above the Overview. The other sections follow from most to least important: what runs now, open cleanup problems, the budget, what is planned, the latest result per platform, the batch history, then the lasting records (persistent resources, quotas, measured durations). These rules and the 🚦 Legend close the file. The title and the section titles stay exactly as written here.
- **Writer:** Only the coordinator writes this file.
- **Updates:** The file changes right after every change of state: a launch, a timer extension, an attach, a run or build that starts or ends, a spend check, a quota answer, a go from the person, a deletion or a leftover. Each update sets `Last updated`, the status emoji of every row it touches and the matching Overview row.
- **Times and costs:** Times are UTC. Each cost says `estimate` (price seen × time) until the billing data arrives, and then `billed`.
- **Sensitive data:** None. No credentials, keys, tokens, passwords, connection strings, IP addresses, host names, presigned URLs, device serials or UDIDs, personal or customer data, e-mail addresses, account or subscription ids, or private absolute paths. Devices are named by role, accounts by provider and credentials by variable name.
- **Unused rows:** Remove the rows and sections of the services and platforms the plan does not use. A section in use that becomes empty keeps its `None` row, with ⚪ where the table has a Status column.
- **Running Now:** "What it runs" names the lines of work and their commits. A row leaves when its machine, run or build ends, and its result goes to the 📜 Batch Log. Market is spot, on-demand or dedicated host. "Ends at" is the shutdown timer, or for a cloud Mac the planned host release (at least 24 hours after allocation).
- **Platforms:** Each row keeps only the latest result, so a broken platform shows even when nothing runs.
- **Budget:** The daily allowance is the share left ÷ the days left.
- **Batch Log:** One row per finished batch, run or build, from every service, own machines included (cost 0). The status covers the run and its cleanup: 🟡 cleanup not proven yet, 🟢 every test passed and cleanup is proven, 🟠 some tests failed but the run and cleanup are fine, 🔴 the run was lost or something was left. CI and Xcode Cloud runs leave nothing to delete, so their "Deleted and proven" is `not needed`. "Jobs and results" reads like `✅ physics (gcc), ❌ render (asan)`, and "Deleted and proven" holds ✅, ❌ or `not needed`.
- **Persistent Resources:** "Kind" is a prepared image, snapshot, deallocated VM, disk or bucket. A persistent VM shows ⚪ while deallocated and 🟢 while a batch uses it.

## 🚦 Legend

Every row of a table with a Status column starts with one status emoji, so the state shows at a glance.

| Emoji | Status | Used for |
| --- | --- | --- |
| 🟢 | Good | Running as planned, finished with every test passing and cleanup proven, quota enough |
| 🟡 | Waiting | Starting, queued, uploading, waiting for the person's go, quota request pending |
| 🟠 | Attention | Timer close while jobs remain, on-demand fallback, cost above its estimate, finished with failed tests |
| 🔴 | Problem | Machine lost, run or build failed to run, credential failure, over budget, resource left after cleanup |
| ⚪ | Idle | Deallocated, stopped, released, nothing running |
| 🔵 | Planned | Queued for a later batch or day |

Results of jobs and tests: ✅ passed, ❌ failed, ⏭️ skipped for a missing capability, ⏳ running.

Cost of a service's share this month: 🟢 under 50 %, 🟡 50 % to under 80 %, 🟠 80 % to 100 %, 🔴 over 100 %. Cost of one batch against the daily allowance: 🟢 inside it, 🟠 needs the person's go, 🔴 started above it.

Platforms: 🐧 Linux, 🪟 Windows, 🍎 Apple (macOS, Mac Catalyst, iOS, iPadOS, tvOS, visionOS), 🤖 Android, 🌐 Web, 🎮 GPU work.

Services: 🔶 AWS EC2, 🔷 Azure, 🏠 Own Machines, 📱 AWS Device Farm, ⚙️ CI.
