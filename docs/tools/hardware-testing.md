# 🧪 Hardware testing

This page explains how to test Haylen on every platform and GPU it supports, from the command line, without continuous integration, in three places: locally, on machines, simulators, emulators and devices you have, in the browser, and remotely in the cloud, on GPUs and phones rented from Amazon Web Services and Microsoft Azure, with the approximate cost of each.

The tests themselves are described in [Testing](testing.md). This page is about where to run them.

## What to run

Every place runs the same suites:

- The engine tests: `haylen engine test`.
- The GPU tests, the conformance suite and the reference scenes of the 2D and 3D renderers on each graphics API: `haylen engine test --gpu`, or one API with `--graphics-api <name>`.
- The test project in its run-all mode, which runs every test of `samples/tests` for two seconds each and ends with a line such as "Of 40 tests, 38 passed, 0 failed and 2 did not run.", after which the log names the tests that did not run and those that failed. The launch argument `--run-all` starts it in a window without a person and quits at the end with the status 1 when a test failed, such as `haylen --dev samples/tests --graphics-api openGl -- --run-all` with the desktop player.
- The benchmarks on each API: `haylen engine bench --gpu`, described in [Benchmarks](benchmarks.md).
- The tests of the category Stress of the test project, `STR-001` to `STR-011`, whose readout shows the API and the GPU time. The launch arguments `--test <code>` open one of them, such as `haylen --dev samples/tests -- --test STR-001` with the desktop player.

Two variables change which GPU a device takes:

| Variable | Effect |
| --- | --- |
| `HAYLEN_TEST_GPU_SOFTWARE=1` | The devices take the software rasterizer of their API, such as WARP on Direct3D. |
| `HAYLEN_TEST_GPU_SOFTWARE_LIBRARY=<path>` | On Windows, the full path of the `d3d10warp.dll` that the tests draw on in place of the one of the system, which `haylen engine test --gpu` sets to [the pinned one](testing.md#the-gpu-tests). |
| `HAYLEN_TEST_GPU_LOW_POWER=1` | The devices take the GPU that uses the least power, such as the integrated GPU of a laptop with two GPUs. |

## Local

### Machines you have

| Machine | What it tests | Commands |
| --- | --- | --- |
| A Mac | Metal on macOS and Mac Catalyst, and the Apple simulators. | `haylen engine test --gpu`, `haylen engine test --gpu --target catalyst` |
| A Windows PC | Direct3D 12, Direct3D 11, Vulkan and OpenGL, on each GPU of the machine. | `haylen engine test --gpu`, then again with `HAYLEN_TEST_GPU_LOW_POWER=1` and `HAYLEN_TEST_GPU_SOFTWARE=1` |
| A Linux PC | Vulkan and OpenGL on the GPU of the machine, on X11 and Wayland. | `haylen engine test --gpu` |
| Any machine with Docker | Linux with Vulkan on Mesa lavapipe and OpenGL on Mesa llvmpipe, which are software rasterizers. | Run `haylen engine test --gpu` inside an Ubuntu container with the Mesa packages that the CI workflow installs. On an arm64 machine, such as a Mac with Apple silicon, those packages also bring Vulkan drivers of hardware that a container lacks, whose loader reports errors that the tests count, so set `VK_DRIVER_FILES` to `/usr/share/vulkan/icd.d/lvp_icd.json` to load lavapipe alone. |

Drivers keep the shaders they compiled in a cache on the disk, so a problem that comes with compiling shows up only while the cache is empty, as in the first run on a new machine. Clear the cache of the driver before each run of a batch that checks such a problem, such as `~/.cache/AMD` on Linux and `%LOCALAPPDATA%\AMD` on Windows for the drivers of AMD.

The windowed runs of the test project need a desktop session that nobody is using, since the app opens a window. GPU tests draw offscreen and need none, except OpenGL on Windows, whose hidden window needs an interactive session.

### What a Linux machine needs

[Building](build.md#requirements) lists what the builds need. The checks take more packages, and a check without its packages does not fail everywhere: some tests skip, with a sentence that says what the system lacks. CTest counts a suite whose tests all skipped as passed, so install everything before a full round:

| Check | Packages of Debian and Ubuntu | Without them |
| --- | --- | --- |
| The engine tests in the tree of the machine | `libx11-dev`, `libxext-dev`, `libxrandr-dev`, `libxcursor-dev`, `libxfixes-dev`, `libxi-dev`, `libxss-dev`, `libxtst-dev`, `libgl1-mesa-dev`, `libegl-dev`, `libwayland-dev`, `libxkbcommon-dev`, `libdecor-0-dev`, `libdbus-1-dev`, `libibus-1.0-dev`, `libudev-dev` | The tree does not configure or does not compile. |
| The windows of Wayland | `sway`, a compositor that runs without a screen | The tests skip that drive a window of Wayland. They need the socket of a running compositor in the variable `HAYLEN_TEST_WAYLAND_DISPLAY`. |
| Videos | `gstreamer1.0-plugins-base`, `gstreamer1.0-plugins-good`, `gstreamer1.0-libav` | The tests of the video decoder skip, and the pages of videos of the test project report an error. |
| The GPU tests without a GPU | `xvfb`, `mesa-vulkan-drivers`, `libvulkan1`, `vulkan-validationlayers`, `libegl-mesa0`, `libgl1-mesa-dri` | Vulkan and OpenGL do not start, or Vulkan draws without its validation, which finds wrong calls. |
| The UI tests of apps | `xvfb`, `xauth`, `dbus`, `at-spi2-core`, `libxtst6`, `ibus-mozc` | The command `haylen app test` stops and names what to install. |
| The warnings of GCC and the rules of the code | `g++`, `clang-tidy` | The commands `haylen engine build --compiler gcc` and `haylen engine tidy` stop. |
| The installers | `desktop-file-utils` | Nothing checks the desktop entry. |
| The checks of the web | Google Chrome, from its own package | The commands with `--target web` find no browser. |

The command `haylen engine test` names [the tests that skipped](testing.md#tests-that-skip) at its end, and with `--require-packages` it fails when one skipped for a missing package.

### Programs that CI built

The test programs take hours to build on a small PC and far less to run, so a machine that only runs the tests takes the programs of a run of the engine on CI, which keeps them for a day in the artifacts `windows-programs` and `linux-programs`. Name the run and the commit that it built:

```sh
gh run list --workflow ci.yml
gh run download <run> --name windows-programs --dir programs
```

The artifact holds one tar file with the programs, their shaders and their lists of tests, at the paths of the checkout. On the machine that runs them:

1. Check out the commit of the run, since the programs read the data of the tests and the docs from the checkout.
2. Unpack the tar file into the checkout, with `tar -xf windows-programs.tar`.
3. Each program finds its files through the paths file beside it, such as `haylen-tests-paths.json`, which names the folders of the machine of CI. Replace the folder of the checkout of CI, `D:/a/haylen/haylen` on Windows, with the folder of yours in every `*-paths.json` of `build/engine/windows-debug/bin`.
4. Run the programs, such as `haylen-tests.exe`, `haylen-lua-tests.exe` and `haylen-gpu-tests.exe`, whose graphics API and GPU the variables `HAYLEN_TEST_GRAPHICS_API` and `HAYLEN_TEST_GPU_LOW_POWER` pick. They need the Visual C++ runtime in Debug, which the build tools of Visual Studio install.

The GPU tests of Windows in that artifact hold the shaders of Direct3D 12, Direct3D 11 and OpenGL ES, which the runners draw with, so Vulkan and OpenGL need a program that the machine builds itself.

### Simulators and emulators

| Target | Command |
| --- | --- |
| iOS and iPadOS simulators | `haylen engine test --gpu --target ios-simulator --device <name>` |
| tvOS simulator | `haylen engine test --gpu --target tvos-simulator --device <name>` |
| visionOS simulator | `haylen engine test --gpu --target visionos-simulator --device <name>`. Install the visionOS platform first with `xcodebuild -downloadPlatform visionOS`. |
| Android emulator | `haylen engine test --gpu --target android` builds the GPU test app, installs it, runs it on Vulkan and OpenGL ES, reads the results back and uninstalls it. It starts an emulator without a window when none is running. |

The UI tests of an app run on the iOS, iPadOS, tvOS and visionOS simulators with `haylen app test <app> --target ios-simulator|tvos-simulator|visionos-simulator --device <name>`, which taps, drags, presses the remote, answers the prompts and taps the notifications there without a window on the Mac, and on the Android emulator with `haylen app test <app> --target android`, which starts the emulator without a window when none is running, as [the UI tests](testing.md#the-ui-tests) describe.

Run the test project with `haylen app run samples/tests --target <target>`. Start its run-all mode from the developer console of the run with `lua require('harness.runner').start()`, so no input reaches the device.

### Real devices

| Device | Command |
| --- | --- |
| iPhone and iPad | `haylen engine test --gpu --target ios --device <name or UDID>`. Unlock the device and keep it unlocked during the run. Sign with your own team through `HAYLEN_APPLE_TEAM`. |
| Apple TV | `haylen engine test --gpu --target tvos --device <name or UDID>`. Pair it with Xcode first. It must be awake with no screen saver showing. |
| Apple Vision Pro | `haylen engine test --gpu --target visionos --device <name or UDID>` |
| Android phone or tablet | `haylen engine test --gpu --target android --device <serial>` |

A change of a shader lands only after these tests passed on a modest Android phone, such as one with the Adreno 610, on Vulkan and on OpenGL ES. The driver of such a phone refuses programs that every desktop, simulator and emulator links, and `GpuShaderPackageTest.MakesEveryProgramOfTheRenderer` makes the programs of every shader package of 2D on it and names each one that the driver refuses, while the scenes of `GpuRenderer3DReferenceTest` draw with those of 3D.

Each run installs a signed test app, runs it, copies the results back and uninstalls it.

#### Plugins on real devices

The plugin tests of the test project run on a device for what a simulator or an emulator cannot show: the camera and the microphone, and the prompts, the notifications, the back button of Android and the remote of a TV on real hardware. They are [UI tests](testing.md#the-ui-tests), which answer the prompts, tap the notifications, go home, close the app and open it again from a notification without a person:

```sh
haylen app test samples/tests --target ios --device <name or UDID>
haylen app test samples/tests --target tvos --device <name or UDID>
haylen app test samples/tests --target android --device <serial>
```

Each run installs the app and its runner, runs the tests, copies the screenshots back and uninstalls both. An iPhone or an iPad stays unlocked during the run, and an Android device has the confirmation of installs over USB turned off, as the settings of its maker name it. tvOS launches no app while the Apple TV sleeps, so each test of the Apple TV presses the remote before it launches the app, which wakes it as the press of a person does. The checks of each test are in the tables of [the UI tests](testing.md#the-tests-of-the-test-project). The app of a plugin of another repository brings UI tests of its own, which run the same way for what that plugin reaches, such as the haptics, the motion sensors or Bluetooth.

Each kind of device runs these plugin tests:

| Device | Tests |
| --- | --- |
| iPhone or iPad | `PLG-008`, `PLG-009`, `PLG-016`, `PLG-017`, `PLG-019`, `PLG-023`, `PLG-024`, `PLG-025`, `PLG-030` and `PLG-033` |
| Apple TV | `PLG-008`, `PLG-009`, `PLG-017`, `PLG-019`, `PLG-023`, `PLG-024` and `PLG-030`, and the keyboard of the search |
| Android phone or tablet | `PLG-008`, `PLG-009`, `PLG-016`, `PLG-017`, `PLG-019`, `PLG-023`, `PLG-024`, `PLG-025`, `PLG-030`, `PLG-032`, `PLG-033` and `PLG-036` |

The posture of the foldable iPhone in DeviceHub is the one check that no API of the system drives, so it stays out of routine runs.

## Browser

The web runs in Chrome, which `haylen engine test` starts without a window. Install Chrome or Chromium first.

| What | Command |
| --- | --- |
| GPU tests on WebGPU and WebGL2 | `haylen engine test --gpu --target web` builds the GPU tests to WebAssembly, opens them in a page and reads the results back. Add `--graphics-api webGpu` or `--graphics-api webGl2` for one API. |
| The checks of the page | `haylen engine test --target web` runs the [checks of the web](testing.md#the-error-screen-check-of-the-web), such as the error screen, the text input, the editor and the memory, which only a browser can show. The option `--browser firefox`, or `--browser safari` with an iOS simulator, runs the clipboard check in that browser instead. Add `--graphics-api webGpu` or `--graphics-api webGl2` for one API. |
| The test project | `haylen app run samples/tests --target web` serves the page. Open the address it prints, add `?graphicsApi=webGl2` to choose WebGL2 and `&argument=--dimension&argument=3d` to open the menu on the tests of 3D, and start run-all from the menu. |

Headless Chrome draws through SwiftShader, its software rasterizer, so its GPU times measure the processor. To draw on the real GPU of the machine, start Chrome with `--enable-gpu`, and with `--use-angle=metal` on a Mac, then open the same pages. Safari and Firefox open the page of `haylen app run` too, for a check by hand.

## Cloud

Every platform but the Apple TV and the Apple Vision Pro, which no cloud rents as devices, can be tested on rented machines. Prices change, so check them before a session. The ones below are on demand, in US dollars, at the time of writing.

| Platform | Where | How | Approximate cost |
| --- | --- | --- | --- |
| Linux, software rasterizers | Any small Linux machine, such as an EC2 `t3.large` or an Azure `D2s_v5` | Run the GPU tests on Mesa lavapipe and llvmpipe, as in a container. | About US$ 0.08 to 0.10 an hour |
| Linux, NVIDIA | EC2 `g4dn.xlarge` | [GPU machines on EC2](#gpu-machines-on-ec2) | About US$ 0.53 an hour |
| Linux, AMD | Azure `Standard_NG8ads_V620_v1` | [Microsoft Azure](#microsoft-azure) | About US$ 0.70 to 1.00 an hour |
| Windows, NVIDIA | EC2 `g4dn.xlarge` with Windows | [GPU machines on EC2](#gpu-machines-on-ec2) | About US$ 0.71 an hour |
| Windows, AMD | Azure `Standard_NG8ads_V620_v1` with Windows | [Microsoft Azure](#microsoft-azure) | A little more than the Linux machine |
| Windows, WARP | Any Windows machine without a GPU, such as an Azure `D2s_v5` | Run the GPU tests with `HAYLEN_TEST_GPU_SOFTWARE=1`. | About US$ 0.15 to 0.20 an hour |
| macOS, Mac Catalyst and the Apple simulators | EC2 Mac, such as `mac2.metal` (Apple M1) or `mac2-m2.metal` (Apple M2) | [Macs on EC2](#macs-on-ec2) | About US$ 0.65 to 0.90 an hour, for at least 24 hours |
| iPhone and iPad | Device Farm | [Real devices on Device Farm](#real-devices-on-device-farm) | About US$ 0.17 per device minute |
| Android, emulator | A Linux machine that runs KVM, such as an Azure `D4s_v5` with nested virtualization or an EC2 `.metal` instance | Install the Android SDK and run `haylen engine test --gpu --target android`, which starts the emulator without a window. | About US$ 0.20 an hour on Azure, much more on an EC2 `.metal` instance |
| Android, real devices | Device Farm | [Real devices on Device Farm](#real-devices-on-device-farm) | About US$ 0.17 per device minute |
| Browser, software | Any small Linux machine with Chrome | `haylen engine test --gpu --target web` and `haylen engine test --target web --graphics-api webGl2` | About US$ 0.08 to 0.10 an hour |
| Browser, real GPU | EC2 `g4dn.xlarge` or Azure `Standard_NG8ads_V620_v1`, with Chrome started with `--enable-gpu` | The same pages as [Browser](#browser). | The price of the machine |
| Browsers on Device Farm | Device Farm desktop browsers, such as Chrome, Firefox and Edge | A Selenium session that opens the page of `haylen app run --target web`, served where the browsers reach it. | About US$ 0.005 per browser minute |

### Batch machines

A batch machine runs the checks of many changes at once and starts warm, so a batch spends its time on builds and tests instead of installing tools. Work is grouped into batches: each line of work queues its commits with the checks they need, and one machine runs every queued job in one session.

The Linux batch machine starts from a machine image of EC2 that holds what the Linux jobs of continuous integration install, at the versions of the runner image:

- The GCC, Clang, lld and LLVM of the Ubuntu release of the runners, and uv, which installs the Python that `.python-version` names with the CMake, Ninja and clang-format of the locked development group of the tooling.
- Xvfb with Mesa lavapipe for Vulkan and llvmpipe for OpenGL, and Chrome for the checks of the web.
- The Android SDK with the packages that `haylen doctor --target android` lists and the emulator and system images that the Android jobs install, with their two virtual devices.
- The pinned Emscripten and shader compiler, and sccache.
- A clone of the repository with the sources of the dependencies in `.cache/cpm`, so CPM downloads only the pins that changed since the image was made.

The image holds no build folder, no log, no key and no credential. A new image replaces the old one when the toolchain of continuous integration changes, and only one image and its snapshot are kept.

A batch launches one machine from the image with a fresh key pair, a security group that lets in SSH from the address of the machine that runs the batch alone, and a shutdown timer that terminates the machine on its own. It takes a spot instance in the zone with the lowest spot price, and an on-demand one when spot capacity or quota is missing. An instance type with nested virtualization, such as the `c8i` types of EC2, gives the Android emulator the KVM it needs. The machine sets the kernel setting `vm.mmap_rnd_bits` to 28, as the images of the runners do, since the thread sanitizer of GCC maps its shadow memory at fixed addresses that the larger address randomization of the kernels of EC2 can overlap, and then stops with `unexpected memory mapping`.

Each job of a batch names a commit, a compiler and its steps, such as the engine tests, the GPU tests on Vulkan and OpenGL under Xvfb, the sanitizers, the fuzzers, the test project and the web and Android builds. Every commit reaches the machine as a git bundle, and every job builds in a fresh worktree of its own, so no result comes from the build folder of another tree. The jobs run in parallel, each step writes a log, and the batch ends with one summary of every step and of the compiler cache. Then the worktrees and their build folders are removed and the machine is deleted with its volume, its key pair and its security group, and the listings of EC2 confirm that nothing is left.

Every compile goes through sccache with the bucket of continuous integration, as [the compiler cache](testing.md#the-compiler-cache) describes. The endpoint and the token of the bucket travel from the environment of the machine that starts the batch through the input of SSH into the environment of the batch alone, and never into a file, an argument or a log. sccache hashes the options of every compile without the folder of its worktree or of the shared clone, through `SCCACHE_BASEDIRS`, so the jobs share the objects of the engine and of its dependencies with each other, with later batches and with continuous integration.

The Windows batch machine is a virtual machine of Azure that stays deallocated between batches, so only its disk is billed while it waits. It runs Windows 11 on a size with a GPU, such as `Standard_NG8ads_V620_v1` with a part of an AMD Radeon PRO V620, which runs Direct3D 11, Direct3D 12, Vulkan and OpenGL, with WARP for the software runs. Its disk holds the build tools that [Building](build.md#requirements) lists for the target `windows`, the Direct3D debug layer, sccache and a clone of the repository with its caches, while the builds run on the temporary disk of the size, which a deallocation empties. A batch user signs in on the console at every start through autologon, with a password that only the LSA secret of autologon keeps, so the GPU tests that need a desktop, the swapchains of windows and OpenGL, run in that session through a scheduled task, after SSH built their programs with the compiler cache. A batch starts the machine, gives it a public address and an SSH rule for the address of the machine that runs the batch, runs every queued job, copies the logs back, deletes the build trees, the bundles and the files that the tests leave in the temporary folder, deallocates the machine and removes the address and the rule.

### Amazon Web Services

Amazon rents GPU machines by the hour and real Android and iOS devices by the minute. The tools are the AWS command line (`aws`) with your access keys in the environment variables `AWS_ACCESS_KEY_ID` and `AWS_SECRET_ACCESS_KEY`. Never write the keys into a file, a log or the repository.

#### GPU machines on EC2

| Instance | GPU | Tests | Approximate cost |
| --- | --- | --- | --- |
| `g4dn.xlarge`, Linux | NVIDIA Tesla T4 | Vulkan and OpenGL on the NVIDIA driver | About US$ 0.53 an hour on demand |
| `g4dn.xlarge`, Windows | NVIDIA Tesla T4 | Direct3D 12, Direct3D 11, Vulkan and OpenGL on the NVIDIA GRID driver | About US$ 0.71 an hour on demand |

- New accounts often have no quota for spot GPU instances, so use on demand, or ask for spot quota first.
- EC2 offers no AMD instance `g4ad` in `us-east-1`, `us-east-2` and `us-west-2`, so AMD GPUs come from [Microsoft Azure](#microsoft-azure).
- Install the NVIDIA GRID driver that Amazon publishes in the buckets `ec2-windows-nvidia-drivers` and `ec2-linux-nvidia-drivers`. The machine downloads it from an address that `aws s3 presign` makes with an expiry of a few minutes, so no key ever reaches the machine.
- On Windows, turn off the basic display adapter of the machine before the OpenGL tests, or the window gets the software driver. The GRID driver then shows two displays, so the outputs of the test project open on the second one.
- On Linux, the GRID driver has four display heads without monitors. An X server whose device section holds `Option "ConnectedMonitor" "DFP-0, DFP-1"`, the mode validation `NoEdidModes` and a `MetaModes` of two modes has two displays for the windowed runs and the outputs. Close a window there through the window manager, such as with `wmctrl -c`, since `xdotool windowclose` destroys it under the app.
- A Wayland session on the same X server is a Weston that runs as one of its windows, `weston --backend=x11-backend.so --idle-time=0`. Weston turns its outputs off after five idle minutes by default, and a Vulkan swapchain of the app then waits for a frame that never comes.
- The Japanese input method of Linux is IBus with Mozc, `ibus-mozc`, which starts in direct input, so a test presses the key `Hiragana` after `ibus engine mozc-jp` before it types kana.
- Give the disk at least 80 GB on Windows, where the driver installer needs room.
- Windows builds the engine with what [Building](build.md#requirements) lists for the target `windows`, which a fresh machine lacks: Visual Studio Build Tools, Git for Windows, and Strawberry Perl with its NASM. Run the windowed checks from a scheduled task of the session that autologon opens, with its console hidden so it never takes the keyboard from the app.
- The desktop SDK that continuous integration builds runs on every machine with glibc 2.28 or newer, while its test programs need the glibc of its runner, so a machine with an older Ubuntu builds the test programs itself.
- Ubuntu empties `/tmp` at every boot, so keep downloads in the home folder. A `shutdown` in the `bootcmd` of cloud-init runs before systemd takes it, so arm the shutdown timer from a systemd unit that runs after `multi-user.target`, which also arms it again after a reboot.

#### Macs on EC2

EC2 rents whole Macs on dedicated hosts. Apple's license makes the shortest allocation of a host 24 hours, so a session costs at least a day of the host, about US$ 16 to 22. Batch every Apple test into that day.

1. Allocate a host with `aws ec2 allocate-hosts --instance-type mac2.metal`, and start a macOS instance on it.
2. Install Xcode and the platforms you need, such as `xcodebuild -downloadPlatform visionOS`.
3. Run `haylen engine test --gpu`, `haylen engine test --gpu --target catalyst`, and the simulator commands of [Simulators and emulators](#simulators-and-emulators).
4. Terminate the instance and release the host with `aws ec2 release-hosts` once 24 hours have passed.

The paravirtual GPU of a virtual Mac is not the GPU of a real one, while an EC2 Mac runs on a real Mac, so its Metal results count as hardware results.

#### Real devices on Device Farm

Device Farm runs in `us-west-2` and costs about US$ 0.17 per device minute. The UI tests of an app run there through the tooling, on the phones that `--device-farm` names by the names that Device Farm gives them:

```sh
haylen app test samples/tests --target android --device-farm "Google Pixel 9" --device-farm "Samsung Galaxy S24"
haylen app test samples/tests --target ios --device-farm "Apple iPhone 16"
```

The run builds the app and the runner, the test APK that instruments itself on Android and the runner of the team of the app as an IPA on iOS, creates a project of Device Farm for the run, uploads both, runs them once on each device with a timeout of 30 minutes per device, prints what each device ended with and copies the files that Device Farm keeps of each job, such as the log and the video, into `ui-tests/device-farm-<platform>` of the build folder of the app. Device Farm runs every test on its own, so the files of a job hold the output of its last test alone, and the files of each test that did not pass go into a folder of their own inside the folder of its device. Whatever the run ends with, it deletes the project with its uploads and its run, and then checks that Device Farm no longer lists it. The AWS command line takes the credentials from the environment. A run of the test project and the GPU app on one device takes about 5 to 20 minutes. It rents real iPhones and iPads too: build the test project and the GPU test app as signed `.ipa` files for your team, upload them, and run them the same way.

1. Build the debug APK of the test project with `haylen app build samples/tests --target android`, and the GPU test app with `haylen engine test --gpu --target android`, which leaves it in `build/engine/android-gpu-tests-<abi>-debug/apk/haylen-gpu-tests.apk`.
2. Create a project, upload the APKs and a custom test spec that starts the app in its run-all mode with the launch argument `--run-all` in the extra `dev.haylen.arguments` of its intent, and collect logcat.
3. Choose devices of different GPUs, such as Adreno, Mali, PowerVR and Xclipse, and of old and new Android versions. The free call `aws devicefarm get-device-pool-compatibility` shows which devices accept the app before you pay.
4. Give every job a short timeout, so a hang cannot bill its full default time.

A custom test spec runs a shell script of the test package on a host that reaches the device through `adb -s $DEVICEFARM_DEVICE_UDID`, and keeps what the script writes into `$DEVICEFARM_LOG_DIR`. The `adb` of that host refuses `logcat -v raw`, so read the log in another format. Set the secure setting `immersive_mode_confirmations` to `confirmed` before the first start of an app, or the hint of the system covers it. The GPU test app keeps its results in its own files, which `adb exec-out run-as com.haylen.app.gputests tar -c -C files gpu-test-output` copies out. The D-pad keys of `adb shell input keyevent` move the focus of the test project, and `pm clear` before each start gives the menu the focus of a first start.

The benchmarks of the engine run on the phones of Device Farm the same way, with `haylen engine bench --target android --device-farm "Google Pixel 9"` or `--target ios --device-farm "Apple iPhone 16"`, as the [benchmarks guide](benchmarks.md#phones-and-the-apple-tv) describes. A run of one benchmark on every graphics API of one phone takes a few minutes.

### Microsoft Azure

Azure rents the AMD Radeon PRO V620, which covers AMD GPUs. The tool is the Azure command line (`az`), logged in with `az login`.

| Size | GPU | Tests | Approximate cost |
| --- | --- | --- | --- |
| `Standard_NG8ads_V620_v1`, Linux | AMD Radeon PRO V620 | Vulkan on RADV and on the AMD driver, and OpenGL on the AMD driver, with the kernel that the note below names | About US$ 0.70 to 1.00 an hour |
| `Standard_NG8ads_V620_v1`, Windows | AMD Radeon PRO V620 | Direct3D 12, Direct3D 11, Vulkan and OpenGL on the AMD driver | A little more, for the Windows license |

Prepare the subscription once:

```sh
az provider register -n Microsoft.Compute
az provider register -n Microsoft.Quota
az extension add --name quota
az quota update --resource-name StandardNGADSV620v1Family \
  --scope /subscriptions/<subscription>/providers/Microsoft.Compute/locations/eastus2 \
  --limit-object value=8 --resource-type dedicated
```

The quota of 8 virtual processors holds one machine at a time, so run the Linux machine and the Windows machine one after the other.

The V620 of these machines is a virtual function of a shared GPU, whose driver must load firmware through the host. The Ubuntu 24.04 image of Azure blacklists `amdgpu`, and the `amdgpu` of the newest kernel of the image fails there with `PSP firmware loading failed`. The `amdgpu` of the Azure kernel `6.8.0-1071-azure` loads the firmware, so install that kernel, take `amdgpu` off the blacklist and add Mesa RADV and the Vulkan and OpenGL drivers of AMD. The `amdgpu-dkms` that Azure names does not compile for that kernel, so the module of the kernel is the driver. The OpenGL driver of AMD takes over the EGL of the machine, so Mesa radeonsi does not run beside it. Check the driver version that Azure supports for the size before renting it again.

### UI tests of Windows

The [UI tests of Windows](testing.md#windows) click and type into the desktop of a person who is signed in, so a machine of the cloud runs them once its console signs a user in on its own. A Windows 11 machine of Azure, such as a `Standard_F8s_v2` with the image `MicrosoftWindowsDesktop:windows-11:win11-25h2-pro:latest`, serves, since the tests need no GPU and WARP draws the app. The desktop edition of Windows opens none of the screens of a server, such as the Server Manager, at sign-in. Its image needs Trusted Launch, `--security-type TrustedLaunch`, and `--license-type Windows_Client`, which states that the account holds a license of Windows 11 for the cloud:

1. Create the machine in a resource group of its own, give it a shutdown timer with `az vm auto-shutdown` and with `shutdown /s /t <seconds>` on the machine, open SSH only to the address of your machine, and turn on its OpenSSH server with `az vm run-command invoke`, which runs a PowerShell script on it.
2. Install the build tools of Windows that the [requirements](build.md#requirements) name and the Japanese language with its input method, `Install-Language ja-JP`, which the composition test types with. A language that a service of the machine installs stays out of the languages of the user, so add it there from the session of the user too, with `Set-WinUserLanguageList` and the list that `Get-WinUserLanguageList` returns plus `ja-JP`, or the input method types Latin letters.
3. Copy the sources and build the app with `haylen app build samples/tests --target windows` over SSH, from the environment of `vcvars64.bat`. An archive made with `tar` on macOS holds a file `._<name>` of the attributes of each file unless `COPYFILE_DISABLE=1` is set, and those files break the build.
4. Sign the user in on the console at every start with the `AutoAdminLogon` values of `Winlogon`, turn off the lock screen, the screen saver and the privacy screen of the first sign-in, with the policy `DisablePrivacyExperience` of `OOBE`, and the offers of Windows, with the policies `DisableWindowsConsumerFeatures` and `DisableSoftLanding` of `CloudContent`. Then restart the machine twice, since the first sign-in of a new user can leave the Start menu open, and check that no window is in front of the desktop before the tests run.
5. Give the console a resolution that holds the window of the app whole, 1920 by 1080, since the console of a machine of the cloud starts at 1024 by 768. Windows 11 has no `Set-DisplayResolution`, so a PowerShell script in the session of the user calls `ChangeDisplaySettings` of `user32`, which keeps the resolution for the next sign-ins.
6. Run `haylen app test samples/tests --target windows` in the session of that user through a scheduled task that runs only while the user is signed in, `schtasks /create ... /it`, since a command of SSH runs in a session without a desktop, and start the task through `conhost.exe --headless`, so no console window covers the app. Read its log over SSH.
7. Delete the resource group and check with `az group exists` that it is gone.

Windows keeps an app that the tests start behind the window that is active, so any other window, such as the Start menu or an app that a click opened, takes the clicks meant for the app. The click of a test therefore fails with the name of the window that covers the element, instead of clicking into it.

## XR

Sessions of XR are checked in four places, and each one checks only what the places before it cannot show:

| Place | What it checks |
| --- | --- |
| The test runtime | The engine tests of `haylen engine test` add a runtime of their own through `haylen.xr.Runtimes`, which opens sessions of every mode and hands them frames, views, images, sources of input and actions, so the states, the frame, the drawing of the views, the controllers, the actions of the app and the composition layers run on every platform without a headset. The tests `XRS-001` and `XRS-002` of the test project run on the runtimes `inline` and `simulator` of a window and of the browser. |
| The simulator of visionOS | The runtime `compositorServices`: the immersive space that opens next to the window, the frames and views of the compositor and the pinches of the simulator, with `haylen app run --target visionos-simulator`. |
| The emulator of Android XR | The runtime `openXr` of Android XR, the panel of the app and its spatial container, only once the owner of the project approves the emulator for the machine, since it installs a system image of its own. |
| A headset | The run of ten minutes below, which only real hardware shows. |

A headset plays the app under test in a focused immersive session for ten minutes, and the app logs what the session reports, so the run needs no person to read a screen. It checks five things:

| Check | What passes |
| --- | --- |
| The pace of the frames | `session:stats()` read once a second, whose `missedFrames`, the periods in which the compositor showed no new frame of the app, stay under 1 percent of `frames` after the first ten seconds, while `frameSeconds` stays near the period of `session.frameRate`. |
| The states | The session goes from `idle` through `ready`, `running` and `visible` to `focused`, back to `visible` under a menu of the system, and through `stopping` to `ended` when the app closes it, as `xrSessionStateChanged` reports. |
| The predicted poses | Every frame predicts a display time after the time the frame began, and its views are located while the headset tracks. |
| The permissions | A feature that a permission guards, such as the hands, answers with the state of the permission, granted or denied, and the session goes on without the feature when it is denied. |
| The loss of tracking | A frame whose views are not located while the headset tracks nothing draws no view, and the sources of input report that they are not tracked, until tracking comes back. |

Each check records `passed`, `failed` or `not run` with the headset, the version of its system, the runtime and the graphics API in [what the hardware covers](#what-the-hardware-covers). A check that the hardware at hand cannot run, such as a loss of tracking that nothing on the headset causes, records `not run` with the reason, never `passed`.

## What the hardware covers

These machines and devices ran the whole battery on real GPUs, beyond what continuous integration, the simulators and the emulator show.

| Machine or device | GPU and driver | What passes |
| --- | --- | --- |
| EC2 `g4dn.2xlarge`, Windows Server 2025 | NVIDIA Tesla T4, GRID driver 621 | The GPU tests on Direct3D 12, Direct3D 11, Vulkan and OpenGL. Every test of the test project in a window, started with `--run-all`, on each of the four APIs. The installer of a Lua app, which installs, starts, closes and uninstalls it cleanly, and a C++ app in Debug and Release. Unicode text typed into a field, and an output on the second display. |
| Azure `Standard_F8s_v2`, Windows 11 Pro | WARP | The engine tests. The GPU tests on Direct3D 12 and Direct3D 11 with the debug layer. The UI tests of the test project: typing, a held Backspace, the Microsoft Japanese IME, a paste over a selection, Tab, and a link that a second process of the app hands to the app that runs. The installer of a Lua app, which installs, starts, closes with the status 0 and uninstalls cleanly. |
| EC2 `g4dn.2xlarge`, Ubuntu 24.04 | NVIDIA Tesla T4, GRID driver 620 | The engine tests, built with GCC 13 and CMake 3.28. The GPU tests on Vulkan and OpenGL with an X server of two displays. Every test of the test project in a window, started with `--run-all`, on Vulkan and OpenGL on X11, and on Vulkan and OpenGL on Wayland in Weston, where the software rasterizers of Mesa draw, since the NVIDIA driver presents to no surface of Weston. Text typed into a field, Backspace, a paste over a selection, Unicode text, the Japanese input method of IBus with Mozc and a link through the session bus, read back through AT-SPI. An output on the second display, and the `.deb` and the AppImage of a Lua app, each installed, started, closed through the window manager with the status 0 and removed. |
| Device Farm, Samsung Galaxy S25, Android 16 | Qualcomm Adreno 830 | The GPU tests on Vulkan and OpenGL ES, the run of every test of the test project, the system keyboard of a field and the back key. |
| Device Farm, Google Pixel 9, Android 16 | ARM Mali-G715 | The same as the Galaxy S25. |
| Device Farm, Google Pixel 10, Android 17 | Imagination PowerVR D-Series DXT-48 | The GPU tests on Vulkan and OpenGL ES, the system keyboard of a field and the back key. |
| Device Farm, Xiaomi Redmi Note 13, Android 15 | ARM Mali-G57 MC2 | The same as the Pixel 10. |
| Azure `Standard_NG8ads_V620_v1`, Ubuntu 24.04 | AMD Radeon PRO V620, Mesa RADV 25.2 and the AMD driver 25.10 | The GPU tests on Vulkan on RADV and on the AMD driver with the validation layers, and on OpenGL through EGL without a display. The benchmarks and the tours of the Stress tests on both APIs. |
| Azure `Standard_NG8ads_V620_v1`, Windows Server 2025 | AMD Radeon PRO V620, AMD driver 25.1 | The GPU tests on Direct3D 12, Direct3D 11, Vulkan and OpenGL. The benchmarks and the tours of the Stress tests in a window on the four APIs. |

The Stress tests show how much each phone carries on Vulkan, as frames per second and the mean time of a frame, each with the load it opens with:

| Device | Many sprites (`STR-001`), 20,000 fish | Many bodies (`STR-002`), 3,000 toys at rest | Busy interface (`STR-004`), 12 live cards |
| --- | --- | --- | --- |
| Samsung Galaxy S25 | 120, 7.7 ms | 120, 5.0 ms | 100, 9.9 ms |
| Google Pixel 9 | 35, 28.7 ms | 60, 15.3 ms | 60, 16.0 ms |
| Google Pixel 10 | 38, 26.0 ms | 60, 14.7 ms | 60, 14.7 ms |
| Xiaomi Redmi Note 13 | 20, 50.5 ms | 36, 27.8 ms | 36, 27.5 ms |

No headset ran the checks of XR yet:

| Headset | Runtime | Result |
| --- | --- | --- |
| Apple Vision Pro | `compositorServices` on Metal | Not run, since the project has no Apple Vision Pro. |
| A headset of Android XR | `openXr` on Vulkan and OpenGL ES | Not run, since the project has no headset of Android XR. |
| A headset of OpenXR on Windows | `openXr` on Direct3D 11, Direct3D 12, Vulkan and OpenGL | Not run, since the project has no headset of OpenXR. |

What the hardware cannot show yet:

- The Mali-G57 measures no time on the GPU, since its OpenGL ES has no timer queries and its Vulkan driver offers no timestamps that the Vulkan device reads, so the readouts say "Not measured" there.
- A server of Windows has no touch screen, so the touch keyboard of Windows, which shows for a field only on a touch device, needs a tablet or a laptop with a touch screen.
- Mesa radeonsi runs on no rented GPU, since the OpenGL driver of AMD takes over the EGL of the Azure machine, as [Microsoft Azure](#microsoft-azure) says.

## Saving money

Rented machines bill while they run, whether they test or wait. Follow these rules:

- **Build first, rent second.** Build every binary before any machine starts: Linux binaries in a container of the same processor family, and Windows binaries on a Windows machine. A rented machine only receives the binaries and runs them.
- **One batch.** Plan every test and run them all in one session, never one idea per session.
- **A timer on every machine.** Start each machine with a shutdown timer, such as `shutdown -h +90` in its startup script, and with the instruction to delete itself on shutdown.
- **Delete, then check.** Delete every machine, disk, key pair, security group, bucket and project you created as soon as the results are back. Then check with the listing commands (`aws ec2 describe-instances`, `aws devicefarm list-projects`, `az group exists`) that nothing is left.
- **One group per session.** On Azure, create everything in one resource group, so `az group delete` removes it all. The first virtual network of a region makes Azure create the group `NetworkWatcherRG` outside it, so delete that group too when the session created it.
