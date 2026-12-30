# 🔐 Protected content

This guide explains how a release stores the files of an app: its format, its cryptography, the tools that build and publish it, and how the engine reads, downloads and updates it. Read it to know what a release holds and what it protects, or before you work on the content system. The [loading guide](loading.md) covers the same system from the side of an app, with examples to copy: autoloads, preload groups, scene loads, deliveries, caches, the packages of each store, updates and keys.

An app needs nothing of this page to ship: `haylen app build` makes the release on its own. Read [what a release is](#what-a-release-is) first, whose words the other sections use. After it, [the content tool](#the-content-tool) and [serving a release](#serving-a-release) are for those who publish content, [cryptography](#cryptography) and [compatibility](#compatibility-and-generations) for those who check the security, and [formats](#formats) for those who read the files with a tool of their own.

## What a release is

A release is the form in which an app ships its files. No archive tool opens it, and nobody can change it without the app noticing. It works like this:

- Each file is split into chunks, pieces of up to 4 MiB.
- Each chunk is compressed and encrypted on its own.
- The chunks live in shards, large files that never change once written.
- A manifest, signed by the publisher, carries an encrypted catalog that says which chunks make which file.

The same format serves an app of a few megabytes and one of hundreds of gigabytes, since only the number of shards and chunks grows. An update adds new shards next to the old ones and never rewrites them. The engine reads a release through the same `io::Package` interface as a folder, so asset loading, `require` and `haylen.json` work the same on it.

The code lives in `engine/src/content/`, in the namespace `haylen::content`. The cryptography is in `crypto/`, the wire formats are in `format/`, and the bootstrap that release builds compile in is in `engine/include/haylen/content/`. The content tool lives in `engine/tools/content/`. One implementation serves both the side that writes content and the side that reads it.

### The parts of a release

| Part | What it is |
| --- | --- |
| Chunk | A piece of one file, up to 4 MiB, named by its content ID, the BLAKE2b-256 digest of its bytes. |
| Record | A chunk as it is stored: compressed when that saves space, encrypted and authenticated with XChaCha20-Poly1305, and named by its stored ID. |
| Shard | An immutable `.hpak` file of records with an encrypted index, named after its shard ID, such as `9f2c…e1.hpak`. |
| Catalog | The encrypted table of the files of a domain: their paths, sizes and chunks, and the shard of every chunk. It is the only place that names paths. |
| Manifest | A signed `.hmanifest` file. Its public envelope names the app, the domain, the generation, the range of app builds it serves, the keys and the shards, and the encrypted catalog follows it. |
| Channel descriptor | A signed pointer from an update channel to its current content manifest, with the generation of that manifest. |

A digest is a short fingerprint of some bytes: change one byte, and the digest changes. Authenticated encryption both hides the bytes and proves that nobody changed them.

### Two domains

A release has two domains, each with its own manifest.

- The app domain, `app.hmanifest`, holds `haylen.json`, the index of the [ids of the assets](loading.md#asset-ids) `haylen-asset-ids.json`, the Lua modules and the code of [language runtimes](../core/languages.md) under `source`, the shader packages of 3D under `haylen-shaders` and the manifest and Lua modules of every plugin under `plugins`. They belong to one build of the app, and every Lua module is compiled into bytecode.
- The content domain, `content.hmanifest`, holds the assets under `content`, which updates may replace.

Reading a catalog checks that every file belongs to the domain of its manifest, so a content manifest can never carry code. It also checks that every file of the app domain is required, besides the shader packages of the engine, whose code a page may bring later.

## Reading a release

```cpp
#include "content/ReleasePackage.hpp"

std::shared_ptr<const io::Package> files = io::Package::openFolder(releaseFolder);
std::unique_ptr<io::Package> package = content::ReleasePackage::open(files, keys, trustedKeys, compatibility);
const std::vector<std::uint8_t> map = package->readAsset("maps/island.tmj");
```

The function `ReleasePackage::open` reads `app.hmanifest` and `content.hmanifest` from a package of release files. For each manifest it verifies the signature with the trusted verifying keys and checks the manifest against the `Compatibility` of the running build. Then it decrypts the catalogs with the `KeyRing` of the app. It returns one package that shows `haylen.json`, `haylen-asset-ids.json`, `source`, `haylen-shaders` and `plugins` from the app domain and `content` from the content domain, exactly as a folder would. It finds the shards by their names in the same package of files. A manifest of the wrong domain raises `CorruptManifest`. Nothing in the files is trusted before the signature that covers it is verified.

The package of each manifest is a `content::HpakPackage`. Lookups, `exists`, `getFileSize` and listings read the decrypted catalog alone. A lookup is a binary search over the sorted paths, and a folder is one range of them.

A shard opens the first time a chunk of it is read. Opening reads its header, checks it against the reference of the manifest and decrypts its index into memory, bounded by the entry limit of the index. So mounting a release of any size costs nothing until it is used. At most 16 shards of a manifest stay open. When another shard opens past that bound, the shard used least recently closes its file and drops its index once the reads that hold it end, and it opens again when a read needs it. So a release of any number of shards holds a bounded number of files and indexes. A shard opens once, however many threads ask for it.

A reader of a file, `content::HpakFileReader`, finds the chunks that cover a range in the catalog, then reads and decrypts only those. It keeps the last chunk it decrypted, so reads in order decrypt each chunk once. Several threads read at once. The records of a shard come through the one reader of its file, which reads one range at a time, and when the release files are a zip archive, all of them share the lock of the archive. Authenticating, decrypting and decoding a chunk hold no lock, so threads that read different chunks do that work at the same time.

Every chunk that reaches a caller passed four checks:

1. The record header matches the index of its shard and the catalog in its IDs, its sizes and its codec, so a reader never relies on a size the record does not have.
2. The encryption authenticates the record and its header.
3. The encoded bytes decode to exactly the declared size.
4. The decoded bytes have the content ID that the catalog names.

The catalog is part of the signed manifest. So even someone who extracted the content key cannot change what an app reads without the signing key. Decrypted bytes that fail a check never leave the reader. The decrypted encoded bytes are wiped as soon as they are decoded. The chunk that a reader keeps is wiped before the next chunk takes its place and when the reader ends. A decrypted catalog is wiped when it ends, also when it fails its checks.

## Packages and readers

Every package reads files in ranges through the same interface: a folder, a zip archive, a package in memory or a protected release.

| Method | What it does |
| --- | --- |
| `exists(path)` | Tells whether a file exists. |
| `getFileSize(path)` | Returns the size of a file as a 64-bit number, without reading it. |
| `openReader(path)` | Returns an `io::PackageReader`, whose `read(offset, target)` reads any range of the file and whose `getSize()` returns its size. Several threads may share a reader. |
| `readRange(path, offset, size)` | Reads one range of at most `Package::kMaxReadSize` bytes, fewer when the file ends first. It throws for a longer range, which streams through a reader instead. |
| `read(path)` | Reads a whole file of at most `Package::kMaxReadSize`, one gibibyte. It throws for a larger file, which streams through a reader instead. |
| `list(folder)` | Lists the files under a folder, sorted. A folder package that cannot read one of its folders throws instead of listing part of the files. |

The methods `openAssetReader`, `readAsset` and `readAssetRange` take paths relative to `content`. Lua reads ranges with [`assets.bytes(path, {offset, size})`](../lua-api/assets.md#assetsbytespath-options) and sizes with `assets.fileSize(path)`.

A zip archive stays on disk and reads each entry when it is asked for. An entry stored without compression seeks straight to the range. A compressed entry decompresses forward, and from its start again when a read goes back. Zip archives serve development, such as `haylen --dev app.zip` and the archives that a browser editor hands to the web runtime. Protected releases use shards.

## Streaming

A file that streams never exists whole in memory or on disk, decrypted or not. Its reader reads the ranges that a consumer asks for, and a protected release decrypts and decompresses only the chunks that cover them. So a file of any size costs a window of its bytes and the chunk that the reader keeps. These consumers stream:

| Consumer | How it reads |
| --- | --- |
| Streamed sounds, with `stream = true` | Loading reads the header alone. Each voice decodes through a window of 64 KiB on the I/O pool into about a second of frames ahead of its cursor, a seek reads the range at the new cursor, and the thread that mixes never reads, as the [audio guide](../audio/audio.md#streamed-sounds) describes. |
| `assets.bytes(path, {offset, size})`, `readRange`, `openReader` and `openAssetReader` | They read only the range asked for, which serves large data files of an app. |
| Textures and models, with `stream = true` | Loading reads the small levels of KTX2 images and the coarse levels of meshes, and the finer levels come in ranges as the camera needs them, as [streaming the levels of a texture](../graphics/rendering.md#streaming-the-levels-of-a-texture) and [streaming a model](../3d/models.md#streaming-a-model) describe. |
| Video files | Loading reads nothing of the file. The decoder of the platform reads its ranges as the video plays, while a web page hands the browser the whole file, as the [reference of videos](../lua-api/video.md) describes. |
| Asset types whose `assets::Manager::Type::streams` returns true for their options | Their decoder receives a reader of the file instead of its bytes and runs on the I/O pool, which is how a new kind of large media streams. |

Every other consumer reads a file whole, within `Package::kMaxReadSize`, because it needs all of the file at once.

| Consumer | Why it reads the whole file |
| --- | --- |
| Textures that load without `stream` or whose files hold no levels to stream, such as PNG images, and the images of atlases, particles, bitmap fonts and Tiled tilesets | The image decoder needs the whole compressed image, and the pixels it uploads take more memory than the file. |
| Fonts, of the `font` asset type and of the UI | The rasterizer and the shaper look up tables anywhere in the file for as long as the font lives. |
| Tiled maps and worlds, JSON, localization tables, shaders, SVG images, `haylen.json` and plugin manifests | The parser builds a document from the whole text, and the document takes more memory than the text, so reading the text in ranges would not lower the peak. |
| Lua modules | A module compiles or loads as one chunk. |
| `assets.bytes(path)` without a range | It returns the whole file as one Lua string, and the ranges of the same function serve large files. |

## Building content

The class `content::ReleaseBuilder` builds the release of an app package into a folder of its own: `app.hmanifest` with the shards of the app domain and `content.hmanifest` with the shards of the content domain. It compiles the modules of the scripts with the `content::ModuleCompiler` that it receives, and the format of releases never depends on the language of the scripts, so the Lua layer brings the compiler of Lua modules, `lua::content::BytecodeCompiler`, which the content tool hands the builder.

```cpp
const lua::content::BytecodeCompiler compiler;
content::ReleaseBuilder builder(keys, activeKeyId, signingKey, std::make_shared<const content::RecordCache>(cacheFolder));
content::ReleaseBuilder::Result result = builder.build(*io::Package::openFolder(appFolder), compiler, releaseFolder, earlierReleaseFolder, {.profile = "apple", .appBuild = 14});
```

The app domain takes `haylen.json`, the index `haylen-asset-ids.json` of the ids of the assets, every file under `source`, every shader package of 3D under `haylen-shaders` and, for every plugin that `haylen.json` lists, its `plugin.json` and the files under its `source`. The content domain takes every file under `content`. Nothing else of the package folder takes part, so native sources, notes, plugins that the app does not list and the `.DS_Store` files of file managers never reach a release. The builder decides the domain of every file by its folder, so no file of `source` can ever become content.

A shader package holds the code of a program in the shader language of every graphics API of its platform, and a device runs one of them. So the builder cuts each `.shader` file of more than one language where the code of a language starts and ends, and keeps the parts of each language in shards of their own. The header, the index and the code that several languages share go with the other files. The catalog names the language of each part, and the file reads as one file with the bytes that it had. An app that holds its whole release reads the parts of its language and ignores the others. A shader loads with the parts of the language of its device alone, so `content.isLocal` answers `true` for it, and `assets.shader` loads it at once, as soon as those are on the device. A read of the whole file, such as `assets.bytesAsync` of a `.shader` file, needs every language and brings the missing ones first. [A page](#the-web) downloads the parts of its language alone. The option `startShaders` of `ReleaseBuilder::Options` names the shader packages of the engine that the app needs before it starts, and the code of the others is delivered on demand. The content tool names the packages of the [features of 3D](../3d/rendering.md#features-of-3d) that the app lists, besides those of the surfaces of the engine, such as water, which come with the first material that draws with one. The file `haylen.json` must be valid, as the engine reads it.

The output folder must not exist yet. A release that ships with an app serves its build alone. So both manifests name that build as their whole range of app builds, with generation 1 and no channel.

### Reusing an earlier release

A build that names the folder of an earlier release of the app reuses its shards. It checks each kept shard against the size and the digest that the earlier manifest signs, so a damaged earlier release stops the build instead of reaching the new one. Then it links the shards it keeps into the new folder, or copies them where the file system cannot link.

The class `content::ContentBuilder` builds the shards and the plain catalog of one domain, and `ManifestWriter::write` encrypts the catalog and signs the manifest. The builder takes the files in path order, whatever order they arrive in. It reads each file of the content domain in windows of at most one maximum chunk, so no such file is ever loaded whole. The app domain is the exception: `ReleaseBuilder` reads each of its files whole, at most `Package::kMaxReadSize`, to compile its Lua modules into bytecode, and builds the domain from those bytes in memory.

The builder works in two passes. First it splits every file into chunks and names them. Then it stores the chunks it has not stored yet, reading their bytes again by range. A chunk whose content ID an earlier chunk of the build already stored, or the earlier release given to `reuse` holds, is referenced where it is instead of being stored again. So identical chunks are stored once, a renamed or copied file stores nothing new, and an update stores only the chunks that changed. A file whose bytes change between the two passes stops the build, since a chunk is stored only with the bytes its ID names.

An earlier shard stays in the release only while two things hold: the records that the files still use fill at least half of its bytes, and it holds at most twice the shard target and one record. The chunks that the files still use of any other earlier shard move into the new shards. So a long line of updates never carries more dead bytes than live ones, a release built for a smaller target holds no larger shard, and an ordinary update leaves every earlier shard as it is. New chunks are sealed and written into new shards. The shard list of the result keeps the earlier shards in their order, followed by the new ones, so an update never rewrites an old shard.

### Shard size

A new shard closes before a record would take it past the target size, one gibibyte by default. The exception is a record that continues a file no larger than a sixteenth of the target, since such a file stays whole in one shard. A shard also closes at its limit of records, and a single large file spans as many shards as it needs. A shard grows under a temporary name and takes the name of its ID only when it is complete.

The target is a parameter of the builder, `--shard-target <bytes>` of `haylen-content build`, because a store with a stricter limit per file packs smaller shards of the same format. Android releases aim for 256 MiB, so every shard fits an install-time asset pack of Google Play. The other profiles keep the default.

### Same files, same bytes

The same files and keys always build the same bytes. Chunk boundaries depend only on the bytes of each file, compression is deterministic, and the nonce of every record derives from the record itself. No time, path, user name or random value enters a shard or a manifest. So an unchanged chunk is byte for byte the same record in every build, and a clean build of the same files repeats every file. An update leaves the files of an unchanged domain byte for byte as they were, which keeps small the patches of stores that compare files.

The result of a build reports the new chunks with their plain and stored bytes, the chunks it took from the build cache, the chunks and bytes it reused, the earlier shards it dropped and the earlier shards whose files it lacked.

### The release before

A build follows the release before it with `haylen-content build --previous <folder>`. That folder may hold the release in any layout: the tool finds `app.hmanifest`, `content.hmanifest` and the shard files anywhere under it. So the folder of the last build that shipped serves as it is. It may be the files of its Steam depots, where the shards of each pack sit in a folder of their own, an unpacked APK, an app bundle or a copy of a release folder. A folder without the two manifests, or with one of them twice, stops the build.

A shard can be kept only when its file is there. So the content of the shards that the folder lacks, such as the shards that only a content server holds, is built again, and the tool reports how many were missing. A release that another version of Haylen made in another format keeps none of its shards: the next build starts anew, the tool says so, and a device that has the old release downloads the content whole. A clean machine, such as continuous integration, has no release in its build folder. It names the last build that shipped with `--previous-release` of `haylen app build`, `app run`, `app package` or `app prepare`, whose Release build then follows its release, or of `haylen content build`, whose release the next Release build of the app follows. Its release then keeps the shards of unchanged content byte for byte, which keeps the patches of stores small.

### Build cache

The class `content::RecordCache` keeps the sealed records of earlier builds in a folder. It files each one under the ID of the content key that sealed it, the encoder, which names the version of Zstandard and the compression profile, and the content ID of its chunk. A build that finds the record of a chunk there copies it into the new shard instead of compressing and encrypting the chunk again, which is most of the work of a build.

Records hold only ciphertext, so the cache holds no plain content. Sealing is deterministic, so a cached record is the record a fresh build writes: a build with a warm cache, a cold one or none writes the same bytes. An entry serves only when it authenticates under the key and decodes to the chunk it names. So a damaged or foreign entry only costs the time to seal its chunk again, and deleting the cache never changes a build. The tooling keeps the cache of each app in `build/apps/<app>-<hash>/content-cache/`.

## Lua bytecode

A release ships no Lua text. The class `lua::content::BytecodeCompiler` of the Lua layer, the module compiler that the content tool gives the release builder, compiles every Lua module of the app domain, the files of the extension that its `getExtension` names, `.lua`, under `source` of the app and of every plugin, with the Lua that the engine itself runs. The catalog marks each one as `ModuleBytecode` under the path of its module. So `require('scenes.menu')`, the autoloads and `source/main.lua` resolve exactly as they do in development. A module that does not compile stops the build with the message of Lua, which names the file and the line. Compiling is deterministic, so an unchanged module keeps its chunk and its record from build to build, and a release loads its modules without parsing them.

The bytecode keeps all of its debug information. The chunk name is the package path of the module, such as `source/scenes/menu.lua`, and the lines and the names of local variables stay. So an error in a release reads as in development, as [errors in a release](loading.md#errors-in-a-release) shows. No folder of the machine that built the release enters a chunk, and the bytecode is encrypted in its shard like every other file.

### The format of the bytecode

Bytecode of the wrong format can crash the Lua virtual machine, so its format is part of the release. The function `BytecodeAbi::get` names the format from the header that Lua writes into every chunk, such as `lua-5.5-f0-i4-x4-l8-n8-le`. The name holds the version of Lua, its format, the sizes of an `int`, an instruction, a Lua integer and a Lua number, and the byte order. The compiler names it with `ModuleCompiler::getAbi`, the app manifest records it, and the content tool writes it into the bootstrap of the build, as `Bootstrap::moduleAbi`, from its own Lua, which is the Lua of the SDK that the app links. A release or an update whose bytecode has another format is refused with `ModuleBytecodeIncompatible` before the build reads a module. Every target of the engine runs a little-endian Lua with those sizes, the 32-bit ARM of Android TV and the web included. So the bytecode that the content tool compiles on the build machine loads everywhere.

### Who may load bytecode

Lua never checks the values that bytecode builds, so app code still loads chunks only as text: `load`, `loadfile` and `dofile` refuse bytecode, and `string.dump` does not exist. The module loader of the engine is the one place that loads bytecode. It does so only for a file that `io::Package::isModuleBytecode` reports, which only the package of a protected release does, for the files that its signed and encrypted catalog marks. A bytecode file in a folder, a zip archive or a package in memory loads as text and fails. So bytecode that does not come from a release built with the keys of the app never runs. The loader wipes the bytes of a module once Lua read them.

## Compiled code of language runtimes

The app of a [language runtime](../core/languages.md) ships the code that the compiler of the runtime wrote for its sources, such as `source/tiny/main.tinyc`. The release builder marks the files under `source` of the app whose suffix `ReleaseBuilder::Options::compiledCode` names as `CompiledCode` in the catalog, and keeps their bytes as the compiler wrote them, encrypted in their shards like every other file. The content tool takes the suffixes with `haylen-content build --compiled-code .tinyc`, joined by commas, and the tooling hands it the `code` of the runtime of every app. A catalog that marks a file outside `source` of the app domain as compiled code is damaged, and `haylen-content inspect` names the kind of each file, such as `compiled code`.

```cpp
content::ReleaseBuilder::Result result = builder.build(*io::Package::openFolder(appFolder), compiler, releaseFolder, std::nullopt, {.profile = "apple", .appBuild = 14, .compiledCode = {".tinyc"}});
```

## Chunking

The chunker, `content::Chunker`, implements `fastcdc-v1`. It is a content-defined chunker: it cuts a file where the bytes themselves say, not at fixed offsets. Content built with version 1 depends on these fixed parameters.

| Parameter | Value |
| --- | --- |
| Minimum chunk | 256 KiB |
| Target chunk | 1 MiB |
| Maximum chunk | 4 MiB |
| Hash | A gear hash: `hash = (hash << 1) + gear[byte]`, from zero at the minimum size of each chunk. |
| Gear table | 256 values of SplitMix64 from the seed `0x6861796c656e7631`. |
| Cut before the target | When the top 22 bits of the hash are zero. |
| Cut after the target | When the top 18 bits of the hash are zero. |
| Cut at the maximum | Always. |

A file up to the target size stays one chunk, and chunks never cross from one file into another. An insertion or a deletion changes only the chunks around it. Every chunk after it finds its old boundaries again, keeps its bytes and its ID, and is reused by an update. The tests pin the cuts of a known input, as an independent implementation computes them.

## Compression

Each chunk is compressed on its own, so any chunk decodes without the others. A codec and its profile pin every setting that shapes the stored bytes, and both are part of the stored ID and of the authenticated record header.

| Codec | Profile | Meaning |
| --- | --- | --- |
| 0, none | 0 | The chunk as it is. |
| 1, Zstandard | 1 | Level 12 in one frame that records its content size, without a checksum, which the encryption makes redundant, and without a dictionary. |

A chunk is stored as it is when compression saves less than a thirty-second of it, as with media that is compressed already. Decoding needs exactly the declared size. A frame that would decode to more or fewer bytes, or that asks for a window larger than any chunk needs, is rejected, which stops decompression bombs.

## Cryptography

The engine uses [Monocypher](https://monocypher.org), an audited library without dependencies that builds the same on every target, the web included. Haylen implements no cryptographic primitive itself. The classes of `engine/src/content/crypto/` are the only ones that call Monocypher, and the rest of the engine goes through them, such as the network through `KeyExchange` and `Aead`. C++ code that holds a secret, such as a key that a `KeyProvider` reads, wipes its bytes with `content::SecureMemory::wipe` of `haylen/content/SecureMemory.hpp`.

| Use | Algorithm |
| --- | --- |
| Records, shard indexes and catalogs | XChaCha20-Poly1305 with a 256-bit key, a 192-bit nonce and a 128-bit tag. |
| Content IDs, stored IDs, shard IDs, manifest IDs and key IDs | BLAKE2b-256. |
| Key and nonce derivation | Keyed BLAKE2b. |
| Manifests and channel descriptors | Ed25519 signatures. |

A nonce is a value that must never repeat under one key, and a tag is the proof that the encrypted bytes were not changed.

### Keys

The content of an app is encrypted under its content key, 32 random bytes of its own, so no two apps share a key. The engine never uses the key itself. Instead, `content::ContentKey` derives a subkey for each purpose, keeps only the subkeys and the key ID, and wipes them when it ends. In the table below, a label is its length in one byte followed by its ASCII characters.

| Value | Derivation |
| --- | --- |
| Key ID | BLAKE2b-256 keyed with the content key, over the label `haylen/hpak/v1/key-id`. |
| Subkey of a purpose | BLAKE2b-256 keyed with the content key, over the label of the purpose followed by the key ID. |
| Purposes | `haylen/hpak/v1/chunk` for records, `haylen/hpak/v1/shard-index` for shard indexes, `haylen/hpak/v1/catalog` for catalogs and `haylen/hpak/v1/nonce` for nonces. |

The derivation stops at the purpose on purpose. A record is content-addressed: the same chunk keeps the same stored ID, the same nonce and the same bytes in every shard, patch and segment of the local store that holds it. That is what lets a patch reuse the records of earlier shards, the store keep a record once for every manifest that names it, and a collection move records between segments without decrypting them. A subkey for each shard, package or generation would encrypt the same chunk differently in each of them, so every move would rewrite it, and every rebuild would change bytes that nothing changed.

The context of a message therefore goes into its nonce and its authenticated data instead. A record binds its codec, profile, sizes and IDs, a shard index binds the header of its shard, and a catalog binds the envelope of its manifest. So no two messages share a nonce, and none can move to another context unnoticed. Apps are isolated by their keys, since each app has its own. The generation of a release lives only in its signed manifest, so a new generation changes no record that stayed the same.

Manifests and shard headers name keys by their IDs, never by their bytes. A `content::KeyRing` holds every key that an app can decrypt with and finds them by ID. So content under a new key and installed content under the previous one live side by side while keys rotate. Each shard opens with the key that its header names, and each catalog with the key that its manifest names. A key that the ring lacks raises `UnknownKeyId` with the ID.

The private signing key exists only where content is published. An app carries only the verifying keys it trusts, each named by its ID, the BLAKE2b-256 digest of the label `haylen/hpak/v1/signing-key-id` followed by the public key.

### Keys in the app

An app opens the release it ships with the bootstrap that its release build compiles in, `content::Bootstrap` in `haylen/content/Bootstrap.hpp`. The bootstrap holds:

- The identifier of the app, its build number, its content profile and the format of the module bytecode that the build loads, which a release must match.
- The public keys that sign its manifests.
- The `content::KeyProvider` of its content keys.

The content tool writes the bootstrap of each app from its key folder as C++ source, `HaylenBootstrap.cpp`. The backend of every target compiles it into the release build of the app, and a static member of that source installs it with `Bootstrap::install` before `main`. So every app carries keys of its own, and no key sits in a resource, a manifest, `haylen.json`, `Info.plist`, the Android manifest, `BuildConfig` or a script.

The bootstrap holds the content keys in a `content::EmbeddedKeyProvider`, with each key as two binary constants. One is a mask, BLAKE2b-256 keyed with the key over the label `haylen/bootstrap/v1/mask`. The other is the key combined byte by byte with the BLAKE2b-256 digest of the label `haylen/bootstrap/v1/pad`, the mask and the key ID. So the binary never holds a key, nor its hexadecimal or Base64 text, and the same keys always write the same bootstrap, so an unchanged app builds the same binary. This hides the keys from tools that search binaries for them. It is no cryptographic protection: the app must hold its keys to run offline, and someone who studies its code can recover them, which the [security](#security) section accepts. The real protection of content is the authenticated encryption of its chunks and the signatures of its manifests.

### Opening the release that ships

The runtime opens the package that ships with an app through `content::BundledPackage::open` of `haylen/content/BundledPackage.hpp`. A folder that holds `app.hmanifest` opens as a protected release with the bootstrap of the app, and any other package opens as it is, which is what development builds ship. On Windows and Linux the runtime finds the release in the folder `app` next to the executable. On Apple platforms it finds it in `app` of the resources of the bundle. On Android it finds it in the flat folder `app` of the APK assets, whose shards the APK keeps uncompressed, so the runtime reads their ranges in place.

The runtime asks the provider for every key it lists, derives the subkeys of each one into the `KeyRing` and wipes the key. A key that the provider cannot give, or that does not match its ID, raises `KeyUnavailable`, which names the key ID and asks to install the app again. A release in a build without a bootstrap raises `KeyUnavailable` too, and never opens in any other way.

A build with a bootstrap plays only its protected release. A folder without `app.hmanifest` in its place raises `MissingManifest`. The Windows and Linux hosts never fall back to `app.zip`, the player ignores a package that its command line names, and the web runtime refuses the files of the page that the editor API sends. So plain files that someone puts in place of a release never run. The format never depends on how the keys arrived, and no key reaches Lua.

### Keys that arrive later

Content published later may need a key that the app does not hold, such as an update under a rotated key that the service of an online game hands out only to players who signed in. A plugin of the process adds a provider of its own through the service `haylen.content.KeyProviders` of the plugin contract, which the kernel provides, from its start, before the first app opens its release. Its provider implements the interface `haylen.content.KeyProvider`, which lists the IDs of its keys, writes a key into the memory of a data view and answers a request for a key that it does not hold yet. Every release of the process asks the keys of its bootstrap first and then the providers of the plugins in the order they were added: the release opens with the keys of every provider, and a key that it lacks goes to `requestKey` of each provider in turn until one gives it. A provider leaves with `KeyProviders.remove` or with its owner, and the releases that open from then on no longer ask it.

```cpp
class GameKeysPlugin final : public core::Plugin, public content::KeyProviderProvider {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("game-keys");
        definition.setScope(core::PluginDefinition::Scope::Process);
        definition.require(content::KeyProvidersClient::kName, providersObject);
    }

    void startProcess(core::Kernel&) override {
        content::KeyProvidersClient(providersObject).add(getClient(), getOwner());
    }

  private:
    void getKeyIds(HaylenSink ids) override;
    [[nodiscard]] bool getKey(std::span<const std::byte> id, varn_dataview* target) override;
    void requestKey(std::span<const std::byte> id, HaylenCallback done) override;
    void release() noexcept override {}

    HaylenObject providersObject{};
};
```

When the manifest of an update names a key that the ring lacks, the updater asks the provider for it once. It then reads the offer again with the new key in the ring, so the update installs as any other. A provider that does not give the key fails the check with `KeyUnavailable`, which names the manifest and the key in `manifestId` and `keyId`, while the app plays the content it holds. The ring that gains a key replaces the one before it, so content that is already open keeps the keys it opened with. A request for a key that the provider is already asked for waits for the same answer, so the provider hears of each key once, and the answer reaches every request after the release lets go of its lock, so an answer may read the keys of the release or ask for another key.

A provider that fetches a key over the network with the HTTP client of the engine, from C++ or through the service `haylen.net.Http`, sets `confidential` on the request. Every other request passes through the interceptors that the plugins of the app added, which read its address, its headers and its answer, the key included, as [interceptors](../network/networking.md#interceptors) describes.

A provider that obtains keys at run time keeps them, such as in the keychain or the keystore of the device, and lists them from the next start. Content in the local store under a key that the provider does not hold when the app starts stays in the store. The app plays the content before it until a start at which the provider holds its key.

### Nonces

Each nonce derives from everything that identifies the message it encrypts. So the same message always encrypts to the same bytes, which keeps unchanged records identical across builds. Two different messages never share a nonce, since that would take a collision of BLAKE2b. Every nonce is BLAKE2b-192 keyed with the nonce subkey, over the label of the purpose of its message followed by the identity of the message.

| Message | Identity |
| --- | --- |
| Record | The first 88 bytes of its header: its codec, profile, sizes, content ID and stored ID, which digest the encoded bytes. |
| Shard index | The BLAKE2b-256 digest of the first 104 bytes of the shard header followed by the plain index. |
| Catalog | The BLAKE2b-256 digest of the context of its manifest, the envelope before its catalog fields, followed by the plain catalog. |

The generation of a release takes part in no key and in no nonce of a record, so a new manifest never changes the bytes of an unchanged record. A change of these derivations is a new version of the format.

### Identifiers

| Identifier | Digest |
| --- | --- |
| Content ID | BLAKE2b-256 of the plain chunk. |
| Stored ID | BLAKE2b-256 of the codec byte, the profile byte and the encoded chunk. |
| Shard ID | BLAKE2b-256 of the label `haylen/hpak/v1/shard-id`, the key ID, and the stored ID and the 64-bit record offset of every record in the order of the file. |
| Shard file digest | BLAKE2b-256 of the whole shard file. |
| Application | BLAKE2b-256 of the label `haylen/hpak/v1/application` followed by the identifier of the app. |
| Manifest ID | BLAKE2b-256 of the label `haylen/hpak/v1/manifest-id` followed by the signed envelope. |

## Formats

Every field is an unsigned integer in little-endian order or a run of bytes, at the offset that the tables give. No structure is the memory layout of a C++ type. Offsets and sizes are 64 bits wide everywhere. Reserved bytes are zero, and a reader rejects them otherwise. A string is a 16-bit length followed by its bytes.

### HPAK shard

A shard is a header of 160 bytes, then the records one after another, then the encrypted index, which ends the file.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 8 | Magic: `HPAK` followed by the bytes `0D 0A 1A 0A`. |
| 8 | 2 | Format version, 1. |
| 10 | 2 | Header size, 160. |
| 12 | 4 | Flags, zero. |
| 16 | 32 | Shard ID. |
| 48 | 32 | Key ID. |
| 80 | 8 | Offset of the index. |
| 88 | 8 | Size of the index, 64 bytes per entry. |
| 96 | 8 | Number of entries. |
| 104 | 24 | Nonce of the index. |
| 128 | 16 | Reserved. |
| 144 | 16 | Tag of the index. |

The first 144 bytes of the header are the additional data of the encryption of the index, so the index authenticates the header too.

### Record

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | Magic: `HPKR`. |
| 4 | 2 | Record version, 1. |
| 6 | 1 | Codec. |
| 7 | 1 | Profile. |
| 8 | 8 | Plain size, from 1 byte to 4 MiB. |
| 16 | 8 | Encoded size, the plain size when stored as it is and smaller when compressed. |
| 24 | 32 | Content ID. |
| 56 | 32 | Stored ID. |
| 88 | 24 | Nonce. |
| 112 | 16 | Tag. |
| 128 | Encoded size | Ciphertext of the encoded chunk. |

The first 112 bytes of the header are the additional data of its encryption, so no field changes without failing authentication.

### Shard index

The plain index is one entry of 64 bytes per record, sorted by stored ID without repeats, and it holds no path.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 32 | Stored ID. |
| 32 | 8 | Offset of the record. |
| 40 | 8 | Encoded size. |
| 48 | 8 | Plain size. |
| 56 | 1 | Codec. |
| 57 | 1 | Profile. |
| 58 | 6 | Reserved. |

Every record lies between the end of the header and the start of the index, and no two records overlap. A shard holds at most 2097152 records, which bounds its index at 128 MiB.

### Catalog

The plain catalog is a header of 64 bytes followed by four tables, in this order, which fill it exactly.

| Offset | Size | Header field |
| --- | --- | --- |
| 0 | 4 | Magic: `HCAT`. |
| 4 | 2 | Catalog version, 2. |
| 6 | 2 | Reserved. |
| 8 | 8 | Number of files. |
| 16 | 8 | Number of chunks. |
| 24 | 8 | Number of parts. |
| 32 | 8 | Size of the string table. |
| 40 | 24 | Reserved. |

| Offset | Size | File, 40 bytes, sorted by path without repeats |
| --- | --- | --- |
| 0 | 8 | Offset of the path in the string table. |
| 8 | 4 | Length of the path, at most 1024 bytes. |
| 12 | 1 | Kind: 0 for a file, 1 for the bytecode of a module, 2 for the compiled code of a language runtime. |
| 13 | 1 | Delivery: 0 required, 1 prefetch, 2 on demand. |
| 14 | 2 | Reserved. |
| 16 | 8 | Size. |
| 24 | 8 | First part. |
| 32 | 8 | Number of parts. |

| Offset | Size | Chunk, 88 bytes, sorted by stored ID without repeats |
| --- | --- | --- |
| 0 | 32 | Stored ID. |
| 32 | 32 | Content ID. |
| 64 | 8 | Plain size. |
| 72 | 8 | Encoded size. |
| 80 | 4 | Shard, its position in the shard list of the manifest. |
| 84 | 1 | Codec. |
| 85 | 1 | Profile. |
| 86 | 1 | Shader language whose devices alone read the chunk, by its number in `gpu::Language`, or 0 for a chunk that every device reads. Only a file that ends in `.shader` may hold a chunk with a language. |
| 87 | 1 | Reserved. |

| Offset | Size | Part, 16 bytes |
| --- | --- | --- |
| 0 | 8 | Chunk, its position in the chunk table. |
| 8 | 8 | Offset in the file where the chunk starts. |

The string table holds the paths of the files one after another. A path is a normalized package path, such as `content/maps/island.tmj`, in valid UTF-8 without control characters or backslashes. The parts of a file follow each other without gaps and end exactly at its size, and an empty file has none. A chunk that several files use, or that one file uses several times, is listed once. So a file of 300 GiB made of one repeated chunk takes 16 bytes per part.

The delivery of a file says when its encrypted bytes must be on the device: before the app starts, in the background after it starts, or only when the app asks for the file. It never says when a file is decoded into memory, and every file of the app domain is required. Only the app domain holds Lua bytecode, and only as Lua modules of the app or of a plugin, files ending in `.lua` under `source` or `plugins/<id>/source`, in a manifest that names the ABI of the bytecode.

### Manifest

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 8 | Magic: `HMAN` followed by the bytes `0D 0A 1A 0A`. |
| 8 | 2 | Manifest version, 1. |
| 10 | 2 | Reserved. |
| 12 | 4 | Size of the signed envelope, counted from offset 0. |
| 16 | 1 | Domain: 0 for the app, 1 for the content. |
| 17 | 1 | Reserved. |
| 18 | 2 | HPAK format version, 1. |
| 20 | 2 | Catalog version, 1. |
| 22 | 2 | Reserved. |
| 24 | 32 | Application digest. |
| 56 | 32 | Signing key ID. |
| 88 | 32 | Content key ID. |
| 120 | 8 | Generation. |
| 128 | 32 | ID of the previous manifest, zero for none. |
| 160 | 8 | Minimum app build. |
| 168 | 8 | Maximum app build. |
| 176 | String | Profile, the platform and store the content was made for, of at most 64 lowercase letters, digits, dashes and dots, and never empty. |
| | String | Channel, with the characters of a profile, empty for none. |
| | String | Module ABI, the format of the module bytecode of the catalog, with the characters of a profile, empty for a catalog without bytecode. |
| | 8 | Number of shards. |
| | 72 each | Shards: shard ID, file size and file digest. |
| | 8 | Size of the encrypted catalog. |
| | 32 | Digest of the encrypted catalog. |
| | 24 | Nonce of the catalog. |
| | 16 | Tag of the catalog. |
| Envelope size | 64 | Ed25519 signature of the envelope. |
| Envelope size + 64 | Catalog size | Encrypted catalog, which ends the file. |

The envelope before the catalog fields is the context of the manifest, the additional data of the encryption of the catalog. Reading a manifest trusts only the size of the envelope before the signature, and only to find the signature. The signing key ID at its fixed offset picks the trusted key, the signature is verified over the whole envelope, and only then is any other field read. The catalog is accepted when its digest matches the one that the envelope signs and its encryption authenticates. No field of the envelope names a path.

### Channel descriptor

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 8 | Magic: `HCHN` followed by the bytes `0D 0A 1A 0A`. |
| 8 | 2 | Descriptor version, 1. |
| 10 | 2 | Reserved. |
| 12 | 32 | Application digest. |
| 44 | 32 | Signing key ID. |
| 76 | 8 | Generation. |
| 84 | 32 | ID of the content manifest. |
| 116 | String | Channel. |
| End − 64 | 64 | Ed25519 signature of everything before it. |

## Compatibility and generations

A `content::Compatibility` holds what the running build accepts: the digest of its app, its build number, its profile and the ABI of the module bytecode that it loads, which whoever opens or builds the release gives it, such as the bootstrap of the build. A manifest of another app, one made for another profile, or one whose range of app builds leaves the build out raises `ManifestIncompatible` with the reason. A manifest whose module bytecode has another ABI raises `ModuleBytecodeIncompatible`. The versions of the shard and catalog formats are checked when a manifest is read, and unknown versions raise `UnsupportedVersion`.

The publisher of a channel raises the generation with every release. The function `ChannelDescriptor::offersUpdate` tells whether a descriptor offers content newer than the generation and the manifest that the app accepted last. It raises `ManifestRollbackRejected` for an older generation, or for the same generation with another manifest, so a server that replays an old descriptor cannot roll an app back. A rollback is published as a new generation that names the earlier content. The function `ChannelDescriptor::describes` tells whether a manifest is the content manifest that a descriptor names for its app, channel and generation.

## The content tool

The tool `haylen-content` is the host tool that builds, verifies, inspects, compares and publishes releases with the format library of the engine, so no format or cryptography exists twice. The format has two sides:

- The engine library holds the reading side: the parsers, the verification, the decryption, the decoding, the downloads and the local store.
- The library `haylen-content-writer` holds the writing side: the builders, the writers of shards, catalogs, manifests and channels, the sealing of records, the compressor, the chunker, the record cache, the Lua compiler and the signing key. The tool, the tests and the benchmarks link it, and no app does. So an app carries no code that signs, seals or compresses content.

The desktop SDK of each machine carries the tool as a host tool, next to the desktop player, so `haylen sdk build --target player` on a Mac, or with the target `windows` or `linux` on those systems, installs it in `build/sdk/desktop-release/<system>-<architecture>/bin/`. The tooling runs only the tool of the system and architecture of this machine, from an SDK of the current engine sources, and stops with the `haylen sdk build` command to run when it is missing. A developer runs it through the `content` commands, and the release builds of every target run it on their own. The commands of [`haylen app bake`](../reference/commands.md#app-bake-boolean) prepare glTF files with the other host tool of the SDK, the model tool `haylen-model`.

| Command of `haylen` | What it does |
| --- | --- |
| `content build <app> --target <target> [--profile <name>] [--previous-release <folder>]` | Builds the release of the app for the content profile of the target into `build/apps/<app>-<hash>/release/<profile>/`, with the plugins of the build profile that `--profile` names, and with the shader packages of 3D that the SDK of the target holds for the features of 3D of the app. It reuses the release before it and the build cache of the app. The release before it is the last one of the build folder that the same identifier and keys signed, or the one under the folder of `--previous-release`. |
| `content verify <app> --target <target> [--release <folder>]` | Checks that the release folder holds the two manifests, the shards they name and nothing else. It checks every shard against the size and digest that its manifest signs, and reads every file whole, which authenticates every chunk. |
| `content inspect <app> --target <target> [--release <folder>] [--chunks]` | Lists each manifest with its generation, profile, range of app builds and shards, and each file with its delivery, size, chunks, stored bytes and shards, with the savings of deduplication. With `--chunks` it also lists every chunk with its offset and IDs. It needs the keys of the app, since the paths are encrypted. |
| `content diff <app> <earlier> <later>` | Compares two releases domain by domain: the chunks they share, add and drop, the new shards, the files added, changed and removed, the files whose delivery changed, and the bytes that an app holding the earlier release downloads to reach the later one. |
| `content publish <app> --target <target> [--profile <name>] [--channel <channel>] --output <tree>` | Publishes the content domain in a tree of static files as the next generation of an update channel: the one that `--channel` names, or else the one that `content.updates.channel` of `haylen.json` names, `stable` for an app that names none. |
| `content compact <app> <tree> [--keep 2] [--oldest-build <build>]` | Deletes the manifests and packs of a publication tree that no channel reaches within its last generations and that no release of the app names. |
| `content keys <app> [--rotate]` | Shows the key folder of the app with the IDs of its keys and its public key, and with `--rotate` adds a content key. |

```sh
haylen content build ~/apps/my-game --target android
haylen content inspect ~/apps/my-game --target android
haylen content diff ~/apps/my-game old-release build/apps/my-game-1a2b3c4d/release/android
haylen content publish ~/apps/my-game --target android --channel production --output ~/cdn/my-game
```

The profile of a release names the platform family it was made for, which every target declares and the targets of one store share: `apple` for every target of the Apple backend, `android`, `windows`, `linux` and `web`. The target `player` has none, since it runs apps in development alone. The build number of a release is the `build` of `haylen.json`, the same number that the stores receive, as the [distribution guide](../tools/distribution.md) describes.

### Staging and the bootstrap

The command `content build` of an app with a content server also lays out the part of the release that ships with the app in `build/apps/<app>-<hash>/release/<profile>.shipped/`, which the release builds of the platforms ship. It does so with `haylen-content stage <release> --keys <folder> --output <folder> [--deferred <folder>] [--packs <folder>] [--app <folder>] [--ship-deferred | --app-only] [--json]`:

- It reads the packs from the `haylen.json` of `--app` and puts the shards of each pack into a folder of the pack under `--packs`.
- With `--ship-deferred`, for an app without a server, it ships the deferred shards too.
- With `--app-only`, for a web page, it ships only the manifests and the shards of the app domain that every device reads.
- With `--json`, it prints one JSON document in place of its sentence. The list `shipped` names the files that ship, and `start` counts what a device without any other file downloads before the app starts: `bytes` for every device, and `languages` with the bytes that each shader language adds.

The whole release stays for `content publish`, which puts the shards that stay behind on the server. The tool also writes the bootstrap of an app with `haylen-content bootstrap --keys <folder> --profile <profile> --build <number> --output <file>`, which the release builds of every backend run on their own. It writes a file that only its owner reads and that keeps its bytes when nothing changed.

### Key folders

The keys of an app live in a key folder of their own, outside every repository, project and build folder.

| System | Key folder |
| --- | --- |
| macOS | `~/Library/Application Support/Haylen/keys/<identifier>/` |
| Windows | `%APPDATA%\Haylen\keys\<identifier>\` |
| Linux | `$XDG_CONFIG_HOME/haylen/keys/<identifier>/`, which is `~/.config/haylen/keys/<identifier>/` by default. |

The folder holds these files:

- `keys.json` names the app, its content key IDs in the order they were added and its signing key ID.
- One `content-<key ID>.key` file of 32 bytes per content key. The last of them encrypts new content.
- `signing.key` holds the 32-byte seed of the Ed25519 signing key.

Only its owner can read the folder: `0700` for the folder and `0600` for its files on macOS and Linux. On Windows its access list grants the user who created it alone and drops the entries that the folders above it pass down. No command prints a key: the commands show IDs and the public key only.

The tooling creates the keys of an app the first time a command needs them, from the random generator of the system. Every later release of the app must be built with the same keys, or installed apps cannot read it, so it warns that the folder needs a backup. In continuous integration, `HAYLEN_KEYS_DIR` names the parent folder of the key folders, and there the tooling never creates keys, so a missing folder stops the build instead of producing a release that no installed app can read. The [loading guide](loading.md#keys) shows how to back the folder up, rotate a key and hand the keys to continuous integration.

### Publication trees

A publication tree is a folder of static files that any web server or content delivery network serves. Every file is named by an opaque ID, so no name tells what a file holds.

```text
channels/<channel>.hchannel    The signed pointer of a channel to its current content manifest, with its generation.
manifests/<id>.hmanifest       Every published content manifest, named by its ID.
releases/<id>.hmanifest        The content manifest of every release whose shards the tree serves, named by its ID.
packs/<ab>/<id>.hpak           Every published shard, named by its ID under the first two digits of the ID.
```

The command `content publish` builds the content domain of the app as the next generation of the channel. It reuses the packs of the current generation, or for the first generation the shards of the release that ships with the app. Every publish also puts the shards of the last release on the server where the tree lacks them, so the assets that this release left behind download from its first start, and records the content manifest of the release in `releases/`, so a compaction keeps those packs. So an installed app downloads only what changed: the publish adds only the packs of new chunks and a new manifest, which names the previous one and serves the build of the app and every later build. Only the content domain is published, since the code of an app belongs to the build that ships it.

An update must name the [build profile](../tools/distribution.md#build-profiles) of the build that it is for. A build of `--profile steam` holds the content of the plugins of that profile, and an update published without `--profile steam` lacks it, so the installed app no longer finds those files:

```sh
haylen content publish ~/apps/my-game --target windows --profile steam --output ~/cdn/my-game
```

A build profile changes the plugins of the app and not its `content.updates`, so the builds of every profile follow the same server and channel. When the plugins of two profiles hold different content, give `content.updates` of `haylen.json` another `channel` or `baseUrl` for the builds of one of them, and publish the update of each with its own `--profile`.

Manifests, releases and packs are immutable. A publish that would write other bytes under a name that exists stops there. The packs it moved into place before then stay, named by no channel, until a later publish uses them or `content compact` deletes them. A channel name has at most 64 lowercase letters, digits, dashes and dots, and any other name stops the publish before it reads or writes a file.

A publish never leaves a channel half done. New packs grow in `staging/` of the tree and move into place, and the new manifest follows. Then the whole new generation is verified against the files in the tree. Only then does the channel pointer move: it is written under another name and renamed over the old one. So a publish that fails at any point leaves every channel at its earlier generation.

The apps of a version of Haylen with another format cannot read what this version writes, so `content publish` and `content compact` stop at a tree that such a version published: keep that tree online for the installed apps, and publish into a new one, whose address `updates.baseUrl` of the next build of the app names.

The command `content compact` keeps the current generation of every channel and the ones before it up to `--keep`, two by default. It also keeps every release in `releases/` with every pack that it names, since an app that someone installed long ago still downloads the assets that its release left behind. It deletes the manifests and packs that none of these names.

A release never leaves by itself. Once nobody plays the old builds, name the oldest app build that still counts with `--oldest-build`, the `build` of `haylen.json`. The releases of earlier builds then leave with the packs that nothing else names, and an app of such a build can no longer download what it lacks. So `content compact ~/apps/my-game ~/cdn/my-game --oldest-build 7` keeps the releases of build 7 and later. The summary says how many releases left and how many stayed.

The command refuses a folder without `channels/`, since that is no publication tree.

## Downloads

Content that is not on the device arrives through a `content::Transport` of `haylen/content/Transport.hpp`, which is `content::HttpTransport` over HTTP or HTTPS unless the app chooses the transport of a plugin, as [a transport of a plugin](#a-transport-of-a-plugin) describes. The transport over HTTP runs on the streaming client of Varn, so a response streams through the engine in pieces and is never held whole. It downloads whole files of a publication tree or of a release, such as channel pointers and manifests, and byte ranges of shards. It checks every response before a byte of it reaches the engine.

| Check | What happens |
| --- | --- |
| Status | A whole file needs the status 200 and a range the status 206. Any other status fails with `UnexpectedHttpStatus` and the status in its details. |
| Range | A partial response must cover exactly the bytes asked for, as its `Content-Range` says. A server that sends another range fails with `RangeUnsupported`. |
| Whole file instead of a range | HTTP lets a server answer a range with the status 200 and the whole file, as a content delivery network does with a shard that it has not cached yet. The whole file then streams from its first byte, and its `Content-Length` must be the size of the shard, which the manifest names, or the answer fails with `RangeUnsupported`. The downloader keeps the whole shard, as [whole shards](#whole-shards) describes, so it never asks for that shard again. |
| Length | A range delivers exactly its size. More fails with `RangeUnsupported`, and a body that ends early fails with `UpdateInterrupted`. |
| Validator | A download that resumes asks only for the bytes it lacks, with `If-Range` and the strong entity tag of the response that sent the bytes it holds, so the server sends the rest of the same file. When the file changed, the server answers with the whole file, which the downloader keeps whole instead of mixing two files. A response without a strong entity tag never resumes. |
| Deadline | One deadline covers a whole request: 30 seconds plus the time the bytes take at 32 KiB per second. A server that sends the whole shard in place of a range gets the time of the whole shard. |
| Certificates | HTTPS verifies the certificate of the server, and a failure is `TlsFailed`. |

The class `content::RangePlanner` turns the records that an app needs from one shard into few requests. Records with a gap of at most 256 KiB between them share one request, which stays within 16 MiB. So many small records cost few requests, a small shard whose records are all needed arrives in one request, and a large shard is never fetched for a few of its records.

A download that fails, such as when the connection drops in the middle of a range, keeps what it received. The records that arrived whole are still checked and written to the store, and the download reports its failure only once they are there, so an attempt right after it, even by an app that starts again, never downloads them again. The record that stopped keeps its first bytes for a resume, as the validator above describes.

### A transport of a plugin

The content manager downloads through the service `haylen.content.Transport` of the [plugin contract](../tools/contract.md). The plugin `haylen.content` requires it, so its provider starts first. The built-in plugin `haylen.content.http` provides it over HTTP. A plugin of any language that brings the network of its platform provides the service under its id, and the app then removes `haylen.content.http` or chooses the provider, in `Application::configurePlugins` or in the `engine.choose` of `haylen.json`, as [replacing a built-in](../core/plugins.md#replacing-a-built-in) describes.

The function `fetch` of the service takes a `Request` with the address, the offset and the size of a range, the largest size that a whole file may have, the size of the file and the validator that a download which resumes appends to, the bytes that it already holds and its time limit in milliseconds. It returns an object of `haylen.content.Transfer`, whose `cancel` ends the download and whose `isActive` tells whether it still runs, and it reports the download through its callback of events on the frame thread: `started` with the validator, the size of the file and whether the server sent the whole file or resumed, `received` with each piece of bytes, `completed` once, or `failed` once with a reason, `offline`, `timeout`, `cancelled`, `network`, `tls`, `rangeUnsupported`, `status` with the status of HTTP, or `interrupted`, and a sentence. A transport checks every response as the table above says before a byte reaches the content manager. A piece that the content manager cannot take cancels the transfer, and the download fails with the reason of the content manager.

```cpp
class StoreTransportPlugin final : public haylen::core::Plugin, public haylen::content::TransportProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("store-network");
        definition.provide(haylen::content::TransportClient::kName, getObject());
    }

    haylen::content::TransferClient fetch(const haylen::content::TransportClient::Request& request, HaylenCallback events) override;
};
```

```json
{
  "engine": {
    "choose": {"haylen.content.Transport": "store-network"}
  }
}
```

The transport has no Lua binding. A plugin provides it before any Lua runs, because the required content downloads while the start of the app holds, and a transport of a script would carry every byte of every shard through the Lua state.

### Whole shards

A shard that a server sends whole in place of a range, also in place of the range of its header, arrives in the order of its file: the header, every record and the index at the end. The downloader reads it one piece at a time, so it holds one record at a time in memory. It checks every record that the store lacks, against the signed catalog when a request waits for it and by its authenticated encryption in every case, and the store keeps it, also when no request waits for it yet. It takes the index of the shard from the same answer and keeps it. So a later request for any record of the shard finds it on the device and asks the server for nothing, and the ranges of the shard that waited for it start no request of their own. A record whose header reaches into the index, or a header of the shard that does not match its size, fails the shard with `CorruptChunk` or `CorruptHeader`, while the records that arrived before stay on the device.

### What a content server needs

A server of protected content serves byte ranges of its files, sends `ETag` and `Content-Length` for them and leaves them uncompressed, since the shards are encrypted and do not compress. Every file of a publication tree is immutable except the channel pointers. So packs and manifests take long cache lifetimes, such as `Cache-Control: public, max-age=31536000, immutable`, and a channel pointer takes `Cache-Control: no-cache`. A server on another origin than a web page allows the requests of the page with `Access-Control-Allow-Origin`, `Access-Control-Allow-Headers: Range, If-Range` and `Access-Control-Expose-Headers: Content-Range, Content-Length, ETag`.

## Delivery

The delivery of an asset says when its encrypted bytes must be on the device: `required`, `prefetch` or `onDemand`, as the [loading guide](loading.md#delivery) explains with examples. Every asset is `required` unless the `content` section of `haylen.json` says otherwise. That section names the server of the content and the assets that may arrive later, and an app without it needs no configuration at all.

```json
{
    "content": {
        "updates": {
            "baseUrl": "https://cdn.example.com/large-world/",
            "channel": "stable",
            "enabled": true
        },
        "delivery": [
            {"match": "world/asia/**", "mode": "onDemand"},
            {"match": "cinematics/4k/**", "mode": "prefetch"}
        ]
    }
}
```

| Setting | Default | What it decides |
| --- | --- | --- |
| `updates.baseUrl` | None, so the app has no server. | The root of the publication tree that `content publish` writes, ending with a slash: an `https` address, or an `http` address of this machine while a release is tested. It serves the updates of the content and the assets that download. Haylen cannot guess where an app hosts its content, so an app that downloads content names it. |
| `updates.channel` | `stable` | The channel whose updates the app takes, such as `beta` for testers, with at most 64 lowercase letters, digits, dashes and dots. |
| `updates.enabled` | `true` | Whether the app checks its channel when it starts and installs newer content in the background. With `false` the server still serves the assets that download, and the app checks and installs updates itself with [`haylen.content`](../lua-api/content.md). |
| `delivery` | None, so every asset is required. | A list of rules. Each rule has a `match` pattern of paths relative to `content/` and either a `mode` or a `pack`. In a pattern, `**` stands for any characters across folders, `*` for any characters inside one folder and `?` for one character. The suffix of a file matches in any case, so `*.png` also takes `Map.PNG`, and every other letter matches as it is. The paths are those of the package, so a rule names `models/ship.glb` for a `models/ship.fbx` that the build converts, and `skies/noon.ktx2` for `skies/noon.exr`. The first rule that matches an asset decides its delivery or its pack, and an asset that no rule matches is required. A build that writes something names each rule of `delivery`, `textures` and `models` that fits no file of the app, such as one with a typo in its pattern, since it changes nothing. Haylen cannot know which content an app needs only in some places, so the app says it. |
| `delivery[].group` | None, so the rule matches its `match` pattern. | The name of a preload group of the group manifest that `groups` names, in place of a `match` pattern. The rule takes the files of the group, in the place of the rule: the path of each file entry and every file under each folder entry. So a rule after it still matches what the group leaves. A group delivers the same files that [`assets.preloadAsync`](../lua-api/assets.md#preload-groups) loads, so the app names each set of files once. |
| `groups` | None. | The group manifest of the rules that name groups, by its path relative to `content/`, such as `groups.json`. It is the file that the app also hands to `assets.defineGroups`. |
| `delivery[].pack` | None, so the asset belongs to no pack. | The name of a pack that a store delivers on its own, such as an expansion that a desktop store installs, with at most 64 lowercase letters, digits, dashes and dots. A pack never holds back the start of the app, never downloads in the background and never comes with an update. Its assets are on the device once its store installs it. |

The settings mean the same on every platform. Only the place of the downloaded bytes differs, as the [local store](#local-store) lists. An app built for a store keeps its server and its rules, and the packs of a store come from that store instead of the server. A web page of a release without a server still downloads, from the place where its release stays on the site, so `updates.baseUrl` matters on the web only for updates.

### Errors of the settings

A wrong setting stops the app before any Lua runs, on the error screen, with one of these messages. The build tools refuse it the same way.

| Problem | Message |
| --- | --- |
| A key that the section does not know | `The key "content" of "haylen.json" has the unknown key "<key>". It takes "updates", "delivery" or "groups".`, and the same for `content.updates` and for a rule of `content.delivery`, such as `content.delivery[0]`. |
| A server that is not `https` and not this machine, or one without the ending slash | `The "content.updates.baseUrl" in "haylen.json" must be an "https" address that ends with a slash, such as "https://cdn.example.com/my-game/", or an "http" address of this machine, not "<value>".` |
| A channel with other characters or longer than 64 | `The "content.updates.channel" in "haylen.json" must have at most 64 lowercase letters, digits, dashes and dots, not "<value>".` |
| A `delivery` that is not a list of rules | `The key "content.delivery" of "haylen.json" needs a list, not <value>.` |
| A rule with both or neither of `match` and `group` | `A rule of "content.delivery" in "haylen.json" needs either a "match" pattern or the name of a preload "group".` |
| A rule that names a group without `groups` | `A rule of "content.delivery" in "haylen.json" names the group "<name>", so "content.groups" must name the group manifest that defines it.` |
| A `groups` path that is empty, absolute or leaves `content/` | `The "content.groups" in "haylen.json" must name a file relative to the "content" folder, such as "groups.json", not "<value>".` |
| A group manifest that the package lacks | `The group manifest "content/<path>" that "content.groups" in "haylen.json" names is not in the package.`, and a manifest that does not follow the [format of groups](../lua-api/assets.md#preload-groups) fails with the message of `assets.defineGroups`. |
| A group that the manifest does not define | `A rule of "content.delivery" in "haylen.json" names the group "<name>", which "content/<path>" does not define.` |
| An entry of a group that leaves `content/` | `The group "<name>" of "content/<path>" has the path "<path>", which is not relative to the "content" folder.` |
| A rule with both or neither of `mode` and `pack` | `A rule of "content.delivery" in "haylen.json" needs either a "mode" or a "pack", since a store delivers a pack on its own.` |
| A pattern that is empty, absolute, or leaves `content/` | `A rule of "content.delivery" in "haylen.json" must match paths relative to the "content" folder, such as "world/asia/**", not "<value>".` |
| A mode other than the three | `The key "content.delivery[<index>].mode" of "haylen.json" needs "required", "prefetch" or "onDemand", not "<value>".` |
| A pack name with other characters or longer than 64 | `The "pack" of a rule of "content.delivery" in "haylen.json" must have at most 64 lowercase letters, digits, dashes and dots, not "<value>".` |

### How a release groups its shards

The release builder keeps the files of each delivery and of each pack in shards of their own, required ones first. So `haylen-content stage` lays out a release for a platform:

- The manifests, the shards of the app domain and the shards that the required files use go into the app.
- The shards that only prefetched and on-demand files use stay behind for the server, which `content publish` fills.
- The shards of each pack go to the store that delivers the pack. The release build lays them out in `build/apps/<app>-<hash>/release/<profile>.packs/<pack>/` for the packaging of the store.

Without a server, the whole release ships with the app except its packs, and every other asset is on the device. Since the shards of a pack hold nothing else, a new build of the app keeps the shards of every unchanged pack byte for byte, and a store that compares files delivers only what changed.

### Packs

A pack is content that a store installs apart from the app. The runtime reads its shards where the store puts them. On Windows, Linux and macOS it reads them from `packs/` next to the executable or the bundle, where the Steam depots that [`haylen app package --format steam`](../tools/distribution.md) lays out for Windows and Linux install them. It also reads them from any folder that `ContentManager::addPackFolder`, or `content.addPackFolder` in Lua, names while the app runs.

A store that delivers packs on request, such as the asset packs of Google Play, does so through a `content::PackSource`. Its native plugin adds the source with `ContentManager::addPackSource`, or `content.addPackSource` in Lua. When the app loads an asset of a pack that the device lacks, the content manager asks each source in turn for the pack, before the content server. A source answers with the folder where the store installed the pack, which joins the release, or with nothing, which passes the pack on to the next source. So the code of the app loads the assets of packs the way it loads any other asset. The store stays a detail of its plugin, which needs the library of the store and so lives in a repository of its own.

A plugin of any language adds a source of packs through the registry `haylen.content.PackSources` of the plugin contract, with an object of `haylen.content.PackSource` and an owner. Its function `acquire` takes the name of a pack and a callback of events, which it calls on the frame thread with `progress` and the bytes that it received of the total, and then once with `delivered` and the folder of the pack, `absent`, which passes the pack on to the next source, or `failed` with a code and a sentence, which fails the load with `storeAssetUnavailable` and its code in the `sourceCode` of the failure. The source leaves when its owner ends or `remove` takes its handle. A source that lets the callback go without `delivered`, `absent` or `failed` fails the load, so no load waits for it.

- On Android, a plugin that declares an `android.assetPacks` contribution in its `plugin.json`, such as `google-play-asset-delivery`, makes the release build turn each pack into an asset pack of Google Play, `fast-follow` or `on-demand`, as the [distribution guide](../tools/distribution.md) describes. Its source of packs fetches the pack from Google Play.
- On iOS, tvOS, visionOS and macOS, a plugin that declares an `apple.assetPacks` contribution for them, such as `apple-background-assets`, makes the Apple release build pack each one as an asset pack of Background Assets that the App Store hosts.

An asset of a pack that is not installed is unavailable, and an asynchronous load of it fails with `storeAssetUnavailable`. The exception is an app with a server, which `content publish` fills with the shards of the packs too. So an app that sells a pack keeps it off a public server.

## Updates

The class `content::Updater` updates the content of an installed app from the channel of a publication tree as one transaction, and `content::Downloader` brings the records it needs. A transaction means that the app either plays all of the new content or none of it.

1. A check downloads the signed pointer of the channel, under an address that changes with every check so no cache answers it. It verifies the signature and checks that the pointer names the app and the channel. A generation older than the one the app accepted last, or the same generation with another manifest, raises `ManifestRollbackRejected`, so a server that replays an old pointer never takes the app back. The same generation as the content that the app plays offers nothing.
2. The check downloads the manifest that the pointer names and verifies it. It checks the manifest against the build of the app, which raises `ManifestIncompatible` for content of another app, profile or range of builds and keeps the content as it is. It decrypts the catalog and finds the chunks of the required files that the device lacks, in the shard files that the app ships with or in the store. A chunk that the app already holds, because the new content keeps a shard or holds the same bytes, is never downloaded again.
3. An install first checks that the device has room for the download. That room covers the records it downloads, their journal entries, the indexes of their shards, the manifest, the records that download at once, and a margin of 64 MiB or a twentieth of the download, whichever is larger. A device without that room raises `DiskFull` with the bytes needed and available before a byte is written, and the content stays as it was.
4. The install downloads the header and the encrypted index of every shard that it needs records from, once, and the store keeps them. Then it downloads the records alone, in ranges that `RangePlanner` joins, with four requests at once. Every record is checked against the signed catalog and the index of its shard, authenticated and decoded on the task pool before the store keeps it, so nothing unverified enters the store.
5. Only once every record is verified does the install write a new state. The state names the new content as active and the content before it as previous, and it is written after the records and the manifest are on the disk. The new content plays from the next start of the app.

### Shared and interrupted downloads

A request for a record that another request is downloading waits for the same download. Cancelling one request stops only the downloads that no other request needs. Requests are foreground work or background work:

- Foreground work is what the app waits for: the required content, the assets that the app loads or brings, and updates.
- Background work is the prefetched content. It holds at most one of the four requests that run at once, and it starts only while no foreground request waits. So what the app asks for never queues behind content that it may need later.

A download that stops keeps the first bytes of the record it was receiving in the staging folder of the store, with the validator of the response, once it holds at least 64 KiB. The next attempt asks only for the rest of that record, in a range that starts with it. Staged bytes may be damaged on the device. A staged file that does not parse, or that holds another record than its name says, goes when a downloader starts, and staged bytes that do not match the size of their record in the index of the shard go before any request. A record that resumed from staged bytes and fails its checks downloads once more, whole, before its requests fail, so damaged staged bytes never keep a record from downloading. Before its first record arrives, an install writes the manifest it brings into the store and names it as pending in the state, so the collection at the next start keeps its records. A crash, a lost network or a full disk at any point leaves the content that the app plays as it was. The records already verified serve the next attempt, and an attempt after a restart downloads only what is still missing.

### Recovery at the start

When the app starts, the release opens the content that the state names as active. It verifies its manifest again, checks it against the build and decrypts its catalog. Content that fails any of these, such as a manifest that the device damaged or lost, falls back to the previous content and then to the content that ships with the app. The release records why in `takeRecovery`, so damaged downloads never keep an app from starting. A store that the device refuses to open leaves the app with the content that it ships. A collection keeps the records of the content that ships with the app, of the active and the previous content and of the content that an install is bringing, and it removes the rest.

## The content manager

The class `content::ContentManager` of `haylen/content/ContentManager.hpp` drives the content of the running app, and `core::Engine::getContent` returns it. The module [`haylen.content`](../lua-api/content.md) gives Lua the same API, and C++ apps use the class directly.

```cpp
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"

haylen::content::ContentManager& content = engine.getContent();
if (!content.isLocal("world/asia/maps/tokyo.tmj")) {
    content.acquire({"world/asia/maps/tokyo.tmj"}, {}, [](const haylen::core::Result<void, haylen::content::Error>& result) {
        if (!result.isOk()) {
            haylen::core::Log::warning("The map did not come down. {}", result.getFailure().what());
        }
    });
}
```

| Method | What it does |
| --- | --- |
| `isProtected()` | Whether the app plays a protected release. |
| `getGeneration()`, `getChannel()` | The generation of the content that plays, and the channel of the app. |
| `getUpdate()` | The update that the last check found, with its generation and the bytes that it downloads and reuses. |
| `getStatus()`, `getProgress()`, `getError()` | What the content does now, the bytes of its download and the last failure with its details. |
| `isLocal(path)`, `isGroupLocal(group)` | Whether every byte of an asset, or of every asset of a preload group, is on the device. |
| `acquire(paths, progress, done)` | Brings assets onto the device and makes them readable for a load that follows. |
| `prefetch(paths, progress, done)` | Brings assets onto the device without reading them in, which `content.prefetchAsync` calls. |
| `bringBeforeStart(paths, ready)` | Holds the start of the app until files that the engine reads before any Lua runs are on the device, and calls `ready` to read them, at once when they are there already. |
| `addPackFolder(folder)` | Reads the shards of a pack from the folder that a store installed it into while the app runs. |
| `addPackSource(source)` | Adds a `content::PackSource` that `acquire` asks for the packs that assets need, before the content server, and returns the `core::Connection` that removes it. |
| `check(done)`, `download(progress, done)`, `apply()` | Asks the channel for newer content, installs it for the next start, and starts the app again on it. |
| `cancel()`, `retry()` | Stops what runs, and tries the required content again after a failure while the app waits for it. |
| `getStatistics()` | Counters for debugging, without any secret, which the Content section of the debug overlay shows. They cover the files and the store, the reads of the content with the shards open, the chunks and bytes decoded with the time they took, and the reads that run. They cover the downloads with their bytes, rate, waiting records and running transfers, and the bytes that an update reuses. A survey on a worker, at most once a second while something reads the counters, adds the shards installed as files, those that the store or the server brings, the chunks that the device lacks and the prefetched ones among them. |

The calls that answer later hand their callback one `core::Result` with the value or the `content::Error` that says why there is none. They take the `core::Lifetime` of their owner last. The end of the owner drops their callbacks, while the download, the check or the update goes on for whoever still needs it.

### The downloads from a plugin

A plugin of any language reaches the downloads of the app through the service `haylen.content.Downloads` of the plugin contract, on the frame thread. The function `getState` tells what the content manager does with the bytes that it received, `isLocal` tells whether an asset is on the device, `isGroupLocal` whether a whole preload group is, `prefetch` brings assets before a level needs them, and `check`, `download`, `apply` and `cancel` drive the [updates](#updates). An answer comes once through its callback with an empty message, or with the `code` of the failure, such as `offline`, and the sentence that says why the work failed. The end of its owner drops the answer while the download goes on. An app without a content server fails `check` and `download` with `unsupported`.

```cpp
const auto downloads = engine.getClient<haylen::content::DownloadsClient>();
const std::array<HaylenString, 1> levels{haylen::core::ContractValues::toC("levels/castle.json")};
// clang-format off
downloads.prefetch(levels, owner, haylen::core::ContractCallback::make<haylen::content::DownloadsClient::Finished>([](const haylen::content::DownloadsClient::Finished& answer) {
    haylen::core::Log::info("The castle {}.", answer.message.empty() ? "is on the device" : "did not come down");
}));
// clang-format on
```

### What the manager does on its own

When the app starts, the manager looks on a worker thread for required content that the device lacks, while the engine holds the start of the app through `Engine::getStartHolds`. Content that ships with the app is there, so the app starts in the next frames. Content that is not there, as on a web page or on a device that cleared its downloads, downloads from the server first, and the app starts once all of it is verified. The download starts only on a device with room for it and the margin of an install, and otherwise fails with `DiskFull` and the room it needs. When downloaded content cannot come back, the manager plays the content that ships with the app instead.

The engine reads a few files of the content before any Lua runs, and it reads each of them only once the manager has it on the device:

- The group manifest of `content.groups`, when a rule of `content.delivery` names a preload group. The rules tell which files belong to packs only once their groups are expanded, so the manager brings the manifest first and expands the groups before it looks for the required content.
- The language files of the folder that the `localization` section names. A subsystem hands such files to `ContentManager::bringBeforeStart`, which calls it back once they are on the device and before the app starts. The languages on the device already are read at once, so the update screen speaks the language of the app. Files that a rule delivers later come down after the required content, behind the same update screen.

So a synchronous read never waits for the network, and an app starts the same way whether its content shipped with it, came from a store or downloads on a web page. Every failure of these downloads shows on the update screen, which tries again. In development, where the folder of the app plays with the deliveries of a release, the start holds for the files that a rule delivers later until the next frame, as a release brings them.

Once the app runs, the manager removes from the store what no retained content uses, downloads the prefetched content, and checks the channel when updates are on, which installs newer content in the background for the next start. Where the store keeps nothing for the next start, as [the content store of the browser](#the-content-store-of-the-browser) describes, the check runs and the install is left to the app. The network and the state of the app steer that work:

- The required content that failed while the app waits for it downloads again as soon as the network comes back. So do a prefetch and an automatic check or install that failed.
- The same work also starts again by itself after a failure that `isRetryable` calls one, such as a server that answers `503` once. The first pause lasts up to a second, each further failure doubles it up to five minutes, and content that arrives makes the next pause short again. Chance shortens each pause by up to half, so the devices that one failure hit do not all ask the server at once. The records that arrived stay, so a new try downloads only the rest. In the background nothing starts, and a request of the app itself, such as a load, reports its failure at once and leaves the next try to the app.
- The prefetch stops while the app is in the background and goes on once it is active.
- When the app becomes active, the manager forgets the records whose segments the device removed meanwhile, as tvOS may do with the caches of a suspended app. It downloads again the required content that they held, once more when the network comes back after a failure, and prefetches again.
- A streamed texture, a streamed model, a sound or a video reads its file long after it loaded. When a part of the file left the device meanwhile, such as a record that the system removed or that a page let go of from its memory, the manager brings that part back while the reader waits, and what draws or plays goes on with what it has. A part that does not come back is logged, and the manager asks for it again after such a pause, when the network comes back, when the app becomes active and when other content arrives.
- Content that the app brings, prefetches or installs downloads only when the device has room for it with the margin that the store keeps free, 64 MiB or a twentieth of the download. So a device without room fails the request with `DiskFull` and skips the prefetch.

The manager publishes `contentUpdateAvailable`, `contentUpdateReady`, `contentUpdateFailed` and `contentRecovered` on the event bus. It publishes `contentRecovered` once the app has started, so the listeners of its main module receive it.

### The update screen

A platform whose own screen still covers the start of the app shows the progress there through the service `haylen.platform.StartScreen` of the plugin contract, so one screen goes from the first byte to the first frame. The loading page of the web does so with [its bar](../tools/distribution.md#web-loader). A download that fails, an app whose cover already went away and an app whose plugin brings an update screen of its own show the update screen.

While the app waits for required content that downloads and no such screen covers it, the engine draws the update screen in the background color of the [splash screen](../tools/distribution.md) of `haylen.json`, with the name of the app. It draws no logo, because the launch screen of each platform shows the logo at a place of its own and fades out into the update screen, so no logo moves as one hands over to the other. A round bar fills as the download goes on, with the bytes received and the size of the download under it. After a failure, the screen gives the reason in plain words, such as an offline device, or a device without room and the room it needs. It then offers a button that tries again and a button that quits where the window of the platform lets an app close itself, which iOS, iPadOS and tvOS never do.

The screen writes its texts in the language of the app, which the languages of the system pick as they do for the app. Each text has a key of the catalog, such as `haylen.content.tryAgain`, that the [localization guide](../core/localization.md#texts-of-the-update-screen) lists, and shows in English while the catalog lacks the key. A language file reads as soon as it is on the device, before the first frame when it ships with the app. So keep the folder of the languages in the package: languages that are themselves among what downloads leave the screen in English until they arrive. A failure that the person can do nothing about reads as one general sentence, and the log of the app names its reason.

A mouse, a finger, Enter, the south button of a gamepad and the select button of a TV remote press the focused button, and the arrow keys and the directional pad move the focus. No screen shows while the manager only finds the content on the device.

A plugin replaces the update screen through the registry `haylen.content.UpdateScreens` of the [plugin contract](../reference/contract.md), such as a screen in the art of the app with a game to play while it downloads. The screen that a plugin adds last shows in place of the screen of the engine. It receives `show` once the start waits, then `update` with the bytes, whether the download failed, whether the platform lets the app quit and the sentence of the status in the language of the app in each frame, `render` in each frame that draws, where it draws through `haylen.graphics2d.Canvases2D`, and `hide` once the content came. It hears the input through `haylen.input.Filters`, and `perform` of the registry tries again or quits for it. A screen whose function fails hides, and the screen of the engine shows the rest of the wait, with the failure in the log.

```cpp
class WaitingScreen final : public haylen::content::UpdateScreenProvider {
  public:
    void show() override {}
    void update(const haylen::content::UpdateScreenClient::Progress& progress) override {
        received = progress.receivedBytes;
        total = progress.totalBytes;
    }
    void render() override {
        // Draw the progress through haylen.graphics2d.Canvases2D.
    }
    void hide() noexcept override {}

  private:
    std::uint64_t received = 0;
    std::uint64_t total = 0;
};

// In the start of the plugin, with the client of haylen.content.UpdateScreens that it requires.
const HaylenHandle handle = screens.add(waiting.getClient(), owner);
```

## The web

A web page ships the same protected release as every other platform, built for the `web` profile, and nothing of the package as it is. The [loading guide](loading.md#web) lists the files of the site. The page downloads the runtime, the two manifests and the shards of the app domain that every device reads before the runtime starts. Those shards hold `haylen.json`, the Lua bytecode and, for an app with 3D, the index of its shader packages of 3D, so they are small. The code of the shaders, of the engine and of the app alike, comes through the content manager in the shader language of the graphics API that the page opened, WGSL for WebGPU or GLSL ES 3.00 for WebGL2, and the page never downloads the other one. An app that lists its [`graphics3d.features`](../3d/rendering.md#features-of-3d) gets the code that it starts with before it starts, and an app without the list gets it with its first view of 3D. Everything else comes through the content manager too, the content that the engine reads before any Lua runs included, as [what the manager does on its own](#what-the-manager-does-on-its-own) describes.

The content never downloads whole. The content manager reads the encrypted index of each shard it needs, and then only the records of the assets that the app needs, by byte range from `app/`. So a page of a game of many gigabytes starts after a download of a few megabytes, once its [delivery rules](loading.md#delivery) let most of the content come later, since every asset without a rule is required. The required content comes down while the loading page still shows its bar, which counts it from the first byte on, the prefetched content follows in the background, and on-demand assets come when the app loads them, exactly as on the other platforms. WebGPU and WebGL2 share the same release and the same store. When a page [loses WebGPU for good](../graphics/rhi.md#another-graphics-api), the app starts again on WebGL2 and brings the code of that language, like content that a device lacks.

### The content store of the browser

What the page downloads stays in the content store of the app, in the private file system of the origin, a folder per app under `haylen-content`. A worker of `haylen-content-store.js` writes it through synchronous access handles, in the order of the changes. It flushes whole files at once and the records of a segment when the store syncs it, before it commits a state. So the records always reach the disk before the state that names them.

The next visit reads the small files of the store before the app starts: its state, journal, manifests and shard indexes. It reads in a record only when the app needs it, so a store of many gigabytes never enters memory. The required content stays in memory for the whole visit. Other records in memory stay within 64 MiB, and the ones read least recently go first, except a record read in the last 5 seconds. A record that a download appends holds no claim to stay until something reads it, so a large download or prefetch never holds more than that. A download that a load waits for reads its records in again before it ends, through `Downloader::Use::Read`, while a prefetch keeps its records on the device only.

Downloads hold back their next transfers while the records that wait to be checked and the bytes that the worker has not written yet pass 16 MiB. So neither the checks nor the writes fall behind the network without a bound. The command `haylen engine test --target web` checks this in a headless browser. A page downloads a file of 384 MiB of a protected release. The check fails when the memory of WebAssembly grows past half of the file, or when the page and its workers keep more than 64 MiB of array buffers after a collection.

A browser that keeps no files for the page, or whose files another tab of the app holds, gives the page a store in memory for the visit instead. The records it downloads stay in memory, since nothing else holds them, within a room of 256 MiB, past which a download fails with `DiskFull`. The next visit downloads them again, and the page says so in the console. An update that downloads by itself plays from the next start, which would find nothing of it here. So such a page still checks its channel, publishes `contentUpdateAvailable` and downloads no update by itself, and the log says so once. An update that the app asks for with `content.downloadAsync()` takes the same room and plays in this visit after `content.apply()`, and one that does not fit fails with `DiskFull`. The saves of the app live apart, in IndexedDB, so clearing the content store never touches them.

The page asks the browser to keep its storage with `navigator.storage.persist()`, and the room that an update needs comes from `navigator.storage.estimate()`. So an update that does not fit fails with `diskFull` before it writes a byte. A browser may still refuse a change past the quota, such as one that lowered the quota after its estimate. The change then fails with `diskFull` and `overQuota` in its data, and the worker keeps no later change. So the files of the browser stay at the last state they hold whole, and every later change of that visit fails with the same code. Browsers decide how much an origin keeps and may clear it, which no page can prevent. Content that the browser cleared downloads again the next time the app needs it.

### Serving a release

A server of the site serves the files of `app/` by byte range, with `206` and `Content-Range`, a strong `ETag` and `If-Range`, and without content encoding for `.hpak` files, which are encrypted and do not compress. The command `haylen app run --target web --config Release` serves the site that way on this machine. A content delivery network does it by default, and the answer of a whole shard to a range, which a network may send for a shard that it has not cached yet, keeps the whole shard on the device, as [whole shards](#whole-shards) describes. A visitor who comes back holds files of an earlier build in the cache of the browser. The site keeps the two builds apart: the page names every file of a release by an [address that changes with its content](../tools/distribution.md#addresses-that-change-with-the-content), such as `app/app.hmanifest?v=5e884898da280471`, and a shard with other content takes another name. So the page alone decides which build a browser opens, and only the page has to be asked for again at each visit:

```text
index.html          Cache-Control: no-cache
app/*.hpak          Cache-Control: public, max-age=31536000, immutable
Every other file    Any lifetime, such as Cache-Control: no-cache
```

On a host whose headers you cannot set, a visitor gets the new build at the latest once the lifetime that the host gives `index.html` ended. Until then the visitor opens the earlier build whole from the cache. An earlier page whose files already left the cache asks the server for them by its old addresses, and gets the files of the new build, since the server reads only the path of an address. That is why `index.html` needs `no-cache`. A proxy or a content delivery network that leaves the part after the `?` out of its keys needs `no-cache` for every file but the shards.

Upload a new build in this order: first the new shards of `app/`, then every other file, then `config.json` and at the end `index.html`. A visitor who still has the page of the earlier build open goes on reading its content from the shards of that build. So keep the earlier shards on the server for as long as such a visit may last, such as a day, and remove them after that. A tool that copies the folder of the site and deletes what the folder lacks, such as `rsync --delete`, takes them away at once.

A page whose release or content server lives on another origin needs, on that server, `Access-Control-Allow-Origin` for the page, `Access-Control-Allow-Headers: Range, If-Range` and `Access-Control-Expose-Headers: Content-Range, Content-Length, ETag`.

## Local store

What downloads bring stays on the device in the local content store of the app, `content::LocalStore`. It lives in a folder of its own, apart from the saves of the app, so clearing it never touches them. It never holds a plain byte: records stay sealed as they arrived, shard indexes stay encrypted, manifests stay signed, and no file of the store names a path.

| Platform | Folder of the store |
| --- | --- |
| macOS, iOS and iPadOS, Mac Catalyst | `Application Support/<identifier>-content`, left out of backups. |
| tvOS | `Caches/<identifier>-content`, which the system may clear, after which downloads bring the content back. |
| Android | `no_backup/<identifier>-content` of the data folder of the app, which Android leaves out of its backups. |
| Windows | `%LOCALAPPDATA%\<identifier>\Content`, which never roams with the profile. |
| Linux | `$XDG_CACHE_HOME/<identifier>/content`, by default `~/.cache/<identifier>/content`. |
| Web | The private file system of the origin, whose quota the browser sets, as [the content store of the browser](#the-content-store-of-the-browser) describes. |

```text
state-a, state-b               The state, written into each slot in turn.
journal-<n>                    The journal of the records: where each one lies, by stored ID.
segments/<n>.hseg              Records one after another, as the shards held them.
manifests/<id>.hmanifest       The signed manifests that the app retains.
indexes/<shard>.hidx           The header and the encrypted index of shards whose records came by download.
staging/<shard>-<offset>.hpart The first bytes of a record whose download stopped.
```

Records go into segments that close near 256 MiB, so a store of a hundred gigabytes holds about four hundred files and never rewrites a large one. Each record that a segment receives gets an entry of 96 bytes in the journal, with a checksum: its stored ID, the ID of the key that sealed it, its segment, its offset and its size. The journal only grows, so a crash can tear only its last entry, which the store finds and drops when it opens. A segment that the platform removed, or that lost its end, takes the records of its entries with it, and downloads bring them back. The store keeps its files open while the app runs. When the platform removes one of them meanwhile, the store treats the file as gone, as the next run would. So when the app becomes active, the store forgets the records of that file, and it writes what downloads again into a new file in the folder, never into the removed one.

The state names the content manifest that the app plays, the one before it and the one that an install is bringing. It also holds the generation that the app accepted last from its channel and the journal of the records. It goes into two slots in turn, `state-a` and `state-b`, each with a sequence number and a BLAKE2b-256 checksum. So a write that a crash or a loss of power tears leaves the other slot whole, and the store opens with the whole slot of the higher sequence. A new state becomes durable only after every record it relies on, since the store flushes the segments and the journal to the disk before it writes the slot. A new build of the app starts again from the content it ships with, keeping the records and the generation it accepted, and a store of another app opens empty.

A collection keeps the records that the manifests of the app use and removes the others. It reads the state and decides what it keeps in the same step that removes the rest, and every change of the state, such as an install that names its content as pending, waits for it or goes first. So an install never loses its records to a collection that runs at the same time. A segment that is less than half alive moves its live records into the newest segment, when the device has room for them and the margin of the store. Without that room, the collection removes only the segments without a live record. On the web, a segment moves only when all of its live records are in memory, and one whose record leaves memory while others move stays for a later collection. It writes a new journal of the live records, switches to it with a new state and only then deletes what it replaced. So a collection that a crash interrupts leaves the store as it was, and so does one that runs when the app stops, which ends between two records. A reader never meets a segment that a collection removes, since the removal waits for the reads that run.

Every record of the store passes the same checks on every read as a record of a shard: its header must match the signed catalog, and its encryption must authenticate. A record that fails leaves the store with `CacheCorrupt`, and the next download replaces it.

### A store of a plugin

A plugin of the process keeps the files of the store where its platform lets it, such as a save area of its own, through the registry `haylen.content.Stores` of the kernel, with an object of `haylen.content.Store` and an owner. The release that ships with the app opens its store through the store that was added last, and through the store of the platform while no plugin added one. The function `open` of the store takes the identifier of the app and returns an object of `haylen.content.StoreFiles`, which reads a range of a file into a view, writes, appends, syncs, truncates, removes and lists the files of a folder of the store, and tells the room that is left. A function of the files that fails with `denied` becomes `PermissionDenied`, one that fails with `outOfMemory` becomes `DiskFull`, and any other failure becomes `CacheCorrupt`, each with the file that it names. The store leaves when its owner ends or `remove` takes its handle, and a release that opened its files keeps them.

## Performance

The command `haylen engine bench --suite content` measures the work of protected content on this machine. It prints the largest single allocation of each measurement, so a reader that starts to hold whole files shows at once. These are the results of one Release build on an Apple M5 Pro with the machine loaded by other work, so they are a ceiling, and absolute values vary from machine to machine.

| Measurement | Result | Largest allocation |
| --- | --- | --- |
| Building the release of 64 MiB of incompressible data, 16 MiB of text, 2000 small files, a Lua module of 2 MiB, a map and a picture | 129 MiB/s | 4.0 MiB |
| Opening the release, with both signatures checked and both catalogs decrypted | 1.2 ms | 0.3 MiB |
| Reading an incompressible file in order from the release | 370 MiB/s | 2.3 MiB |
| Reading it in order from the folder of the app, as development does | 6186 MiB/s | 1.0 MiB |
| Reading a compressible file in order from the release | 1039 MiB/s | 4.0 MiB |
| Reading the incompressible file on 4 threads at once | 1361 MiB/s | 3.0 MiB |
| 2000 reads of 4 KiB at random offsets of one file | 6.4 s | 2.4 MiB |
| Finding 2000 files in the catalog | 0.6 ms | 0 MiB |
| Compressing the text in chunks of 1 MiB with Zstandard | 3120 MiB/s | 1.0 MiB |
| Decompressing them | 20500 MiB/s | 1.0 MiB |
| Encrypting and decrypting them with XChaCha20-Poly1305 | 732 MiB/s | 1.0 MiB |
| Loading a Lua module of 2 MiB from its text in the folder of the app | 14.7 ms | 2.0 MiB |
| Loading the same module as bytecode from the release | 4.9 ms | 1.7 MiB |
| Reading and parsing a map of 1.5 MiB of JSON from the folder | 6.5 ms | 6.0 MiB |
| Reading and parsing it from the release | 6.8 ms | 6.0 MiB |
| Reading the same map cooked as CBOR from the release | 6.5 ms | 6.0 MiB |
| Reading and decoding a PNG of 1024 by 1024 pixels from the folder | 11.3 ms | 4.0 MiB |
| Reading and decoding it from the release | 19.2 ms | 4.0 MiB |
| Reading the same pixels raw from the folder | 0.7 ms | 4.0 MiB |
| Reading them raw from the release | 11.3 ms | 4.0 MiB |
| Building an update that changed a line of the text and one small file | 244 ms | 4.0 MiB |
| Bytes that the update stores beyond the release, and the bytes of chunks it reuses | 2.5 KiB, 87.2 MiB | |
| Planning the download ranges of 100 thousand records | 0.5 ms | 2.0 MiB |
| Adding 256 records of 256 KiB to the local store | 159 MiB/s | 0.25 MiB |
| Building a release of 20 thousand files of 512 bytes | 1.0 s | 4.0 MiB |
| Opening it | 10.8 ms | 3.3 MiB |
| Finding and reading its 20 thousand files | 91 ms | 1.2 MiB |

The reads from the folder of the app come from the file cache of the system, as the reads of the release do. So the difference between them is what protection adds: each chunk is authenticated, decrypted and checked against its content ID before a byte reaches the app. The command `haylen engine bench --suite sprites2d` measures, with the GPU of the machine, what finishing loaded textures on the frame thread costs. While 100 thousand sprites move, a frame takes 8.57 ms on average with 0.36 ms of work on the frame thread. While 48 textures of 1024 by 1024 pixels load in the background and finish within the upload budget of the asset manager, a frame takes 8.69 ms on average and 12.46 ms at most with 0.55 ms of work, and all 48 are ready after 9 frames.

Measured this way, protected content does three things:

- It makes loads faster where the release holds a cooked form. Lua modules load from bytecode three times faster than from their text, 4.9 ms against 14.7 ms for 2 MiB, and an update stores only the chunks that changed.
- It is about neutral where parsing outweighs reading. A map of JSON parses in 6.8 ms from the release against 6.5 ms from the folder, opening a release costs about a millisecond, and textures finish within the upload budget whether they come from a folder or a release, so a frame stays near its time while many of them load.
- It adds an unavoidable cost to every byte it reads, the price of the authentication and the decryption. An incompressible file reads at 370 MiB/s on one thread and 1.3 GiB/s on four, against 6 GiB/s from the file cache, so a PNG of 1024 pixels decodes in 19.2 ms from the release against 11.3 ms from the folder. That work runs on the threads of the task pool, never on the frame thread, and scales with the cores.

The largest allocation of every read stays at the size of one chunk, at most 4 MiB, whatever the size of the file or the release. A read authenticates, decrypts and decompresses the whole chunk that holds its first byte. So reading a file in order costs each chunk once, while a small read at a random place costs a whole chunk, about 3 ms for a chunk of 1 MiB of incompressible data. Formats that read small pieces at random places, such as a database of many records, keep each piece in a file of its own or read their file in order.

A change of the content system keeps these criteria, which the benchmark shows and the tests check where they can:

- A read never allocates more than one chunk, so the memory of a read never grows with its file, and a music stream holds one window of its file and one chunk, as the `AllocationTracker` tests of the readers check.
- Opening a release costs milliseconds and grows with the number of its files, never with the bytes of its content, as a release of 20 thousand files that opens in 11 ms shows.
- Readers on several threads share no lock while they decrypt, so reads scale with the cores, from 370 MiB/s on one thread to more than 1.3 GiB/s on four.
- Decryption and decompression run off the frame thread: the cipher passes 700 MiB/s and the decoder 20 GiB/s on one core.
- An update stores only the chunks that changed and reuses every other one, so a change of a line and of a small file stores 2.5 KiB, and the shards of unchanged content keep their bytes for the patches of stores.
- Lua modules load from bytecode about three times faster than from their text, which is one reason a release ships bytecode.
- The web never holds more of a download than its budget, as the [memory check of the web](../tools/testing.md#the-memory-check-of-the-web) checks in a browser.
- Assets that finish loading on the frame thread, such as textures that upload, stay within the upload budget of the asset manager each frame. The `sprites2d` suite of `haylen engine bench` measures it with textures on the GPU, and the `core` suite with JSON assets loaded in the background and on the frame thread.

### Preparing assets

A release stores the files of the package, and the build may prepare them before. The profiles of `textures` and `models` of `haylen.json` decide it: an image or a model that a rule gives a profile reaches the release in the form that the GPU of the platform reads, and every other file keeps the bytes its author saved. The [loading guide](loading.md#models-and-textures-of-3d) shows both. Each content profile gives its platform a release of its own, so each release carries the formats of its platform alone.

An image without a profile stays a PNG, JPEG or WebP file and decodes off the frame thread. Raw pixels would gain little in its place. The benchmark weighs them with a painted picture of 1024 by 1024 pixels. Decoding its PNG from the release takes 19 ms, while reading its raw pixels takes 11 ms. Both take the same room in the release, 2.5 MiB, because the compression of each chunk shrinks raw pixels about as well as PNG does. So raw pixels would save 8 ms of a worker of the task pool per picture of that size and no byte of a download. A profile of `textures` saves memory of the GPU instead, four to eight times for blocks of 8 or 4 bits for each pixel.

Structured data weighs the same way. The benchmark cooks its map of 1.5 MiB of JSON into CBOR, a binary form of the same tree, and reads it from the release in 6.5 ms against 6.8 ms for the JSON text. Building the tree of values costs most of the load, not reading its text, and both allocate the same 6 MiB for it. A gain of a few percent of one worker per map does not pay for a second form of every data file. Each reader of the engine, Tiled maps among them, would have to accept it, and authors could no longer read the data in the release they inspect. So releases ship data files as JSON.

## Limits

Every parser treats its bytes as hostile. It checks every offset and size against the bytes it has before it uses them, checks counts before it multiplies them, and allocates only what those checks allow.

| Limit | Value |
| --- | --- |
| Chunk | 4 MiB plain, and never more encoded. |
| Records of a shard | 2097152, so an index takes at most 128 MiB. |
| Shards of a manifest | 1048576. |
| Open shards of a manifest | 16. |
| Catalog | 512 MiB. |
| Envelope of a manifest | 128 MiB. |
| Path | 1024 bytes. |
| Profile and channel | 64 bytes. |
| Whole read of a file | 1 GiB, beyond which a file streams through a reader. |

## Errors

Failures of protected content raise `content::Error` of `haylen/content/Error.hpp`, a `std::runtime_error`. Its code tells a damaged install from a missing key, a network that is down or a rejected update. Its details hold the HTTP status of a failed request and the message of the platform, each empty when it does not apply. Messages and details name files, shards and IDs, and never keys or decrypted bytes. Lua sees each code with a lowercase first letter, such as `offline`, in the table of [`content.error`](../lua-api/content.md#contenterror). The method `getFailure` gives the same `core::Failure` that Lua sees, with the code, the message and the details in its data.

The method `isRetryable` tells whether trying again may succeed without a new build of the app. It is true for `Offline`, `Timeout`, `Cancelled`, `NetworkFailed`, `UpdateInterrupted`, `DiskFull`, `CacheCorrupt` and `StoreAssetUnavailable`, such as a network that comes back, room that the user frees on the device, a damaged record of the store that a download replaces or a pack that its store installs later. It is also true for `UnexpectedHttpStatus` without a status, or with a server error of `500` and above, a `408` or a `429`.

| Code | Cause |
| --- | --- |
| `UnsupportedFormat` | The bytes are not the structure they should be, such as a file that is no shard. |
| `UnsupportedVersion` | A structure has a version, or uses a format version, that this build does not read. |
| `CorruptHeader` | A shard header is malformed, a shard file is smaller than its header or has another size than its manifest names, the file holds another shard, or the content tool finds a shard file that is not the one its manifest signs. |
| `CorruptIndex` | A shard index fails authentication or its checks. |
| `CorruptChunk` | A record header is malformed or does not match its index and catalog, or its encoded bytes do not decode to the declared size. |
| `CorruptCatalog` | A catalog fails its checks or holds a file that its domain does not allow. |
| `CorruptManifest` | A manifest or a channel descriptor is malformed, a manifest belongs to the other domain or is not the one that its channel or its file names, or a descriptor names another app or channel. |
| `InvalidOffset` | A shard index places a record outside the data of its shard or over another record. |
| `ChunkAuthenticationFailed` | A record fails authentication, so its shard is damaged or was changed. |
| `ChunkHashMismatch` | A record decodes to other bytes than its content ID names. |
| `CatalogAuthenticationFailed` | A catalog does not match the digest that its manifest signs, or fails authentication. |
| `ManifestSignatureInvalid` | A manifest or a descriptor is signed by a key that the app does not trust, or its signature is not valid. |
| `ManifestIncompatible` | A manifest is for another app, profile or range of builds. |
| `ManifestRollbackRejected` | A descriptor offers an older generation, or the same generation with another manifest. |
| `UnknownKeyId` | The app has no content key with the ID that a shard or a manifest names. |
| `KeyUnavailable` | The provider of the app cannot give a key that it lists, the app ships a release and its build holds no bootstrap, or no provider gives the key of an update, which `keyId` names. |
| `MissingChunk` | A shard does not hold a chunk that its catalog places in it, or a chunk or a part of a shard is not on the device yet and must be downloaded before it is read. |
| `MissingShard` | The file of a shard that a manifest names is missing. |
| `MissingManifest` | A publication tree lacks a manifest that a channel names, the content store lost the manifest of the content that the app plays, or a release build finds plain files or nothing in the place of the protected release it plays. |
| `ModuleBytecodeIncompatible` | The app manifest holds module bytecode of another ABI than the running build loads. |
| `Offline` | The server could not be reached. |
| `Timeout` | A request passed its deadline. |
| `Cancelled` | A download or a check for an update was cancelled. |
| `NetworkFailed` | A request failed in another way, such as an address that the transport refuses or a redirect that it does not follow. |
| `TlsFailed` | The secure connection failed, such as a certificate that does not verify. |
| `RangeUnsupported` | The server answered a range with another range, with more bytes than it announced, or with a whole file of another size than the shard. |
| `UnexpectedHttpStatus` | The server answered with a status other than the file or the range. |
| `UpdateInterrupted` | A download ended before all of its bytes arrived, or a collection of the store stopped before it finished, which leaves the store as it was. |
| `DiskFull` | The device has no room for what the store writes, or lacks the room that an update or other content that downloads needs, which `requiredBytes` and `availableBytes` name. `overQuota` is true when the browser refused a change of the store past the quota of the site. The worker then keeps no later change, so the files of the browser stay at the last state they hold whole, and the page plays the content it held before. |
| `PermissionDenied` | The device does not let the store write its folder. |
| `CacheCorrupt` | A file of the local store is damaged, such as a record that fails its checks, which the store removes so a download replaces it. |
| `StoreAssetUnavailable` | Content is not on the device, and the app names no server to download it from, such as an asset of a [pack](#packs) that its store did not install, or a source of packs failed to deliver a pack. |

## Checks that need devices

The tests of the engine run every part of the content system on the desktop, with a local server and folders that behave like the stores of the platforms. The releases run on the desktop player, the Linux and Windows apps, the iOS and tvOS simulators, Mac Catalyst, the Android emulator and the browsers. A few behaviors belong to devices and stores that no simulator reproduces, so a project checks them on real hardware before it ships.

| Check | Why it needs a device |
| --- | --- |
| A tvOS device that empties the caches of the app when it runs out of room, and the downloads that follow | Simulators never empty the caches on their own, so the tests remove the files of the store themselves instead. |
| Android TV with a remote, through the update screen and the downloads | The emulator images of Android TV run the same code as phones, and only a TV checks the remote and the overscan of a real screen. |
| The packs of a store, such as an asset pack of the App Store or an expansion that a desktop store installs | A store installs them only for an app that it distributes, so the tests point the engine at folders that stand in for them. |
| The quota of a browser on a phone and the eviction of the storage of a site | Desktop browsers rarely evict, and phones decide by the room they have left. |
| An app whose release went into install-time asset packs, installed by Google Play | Only Google Play installs a bundle as the split APKs of its modules. So the tests check the bundle that places the shards in the asset packs and run the universal APK that holds them, and an internal test track of Google Play checks the install. |

## Security

The content system protects against the practical threats to the files of a client app:

- Browsing an app bundle or an APK.
- Extracting it with archive tools.
- Copying images, data and scripts.
- Crawling named assets.
- Changing content without the signing key, whether by accident or on purpose.

Shards hold only ciphertext and opaque IDs, the catalogs that name paths are encrypted, and every chunk is authenticated. The chain from the signed manifest to the content ID of every chunk means that content that decrypts still cannot be changed without the signing key. So a server or a disk that alters a file makes the read fail instead of reaching the app.

It does not protect against a skilled attacker who controls the device: one who inspects memory, captures the GPU, instruments the code that decrypts, or recovers the content key from the app, which must hold it to run offline. The sealing of the keys in the bootstrap only hides them from tools that search binaries, and decoded assets and the Lua that the virtual machine runs are in memory while the app uses them. That is the boundary of every app that runs content on the client. The content key of each app is its own, so recovering it exposes only that app.
