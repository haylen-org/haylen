# 📦 Content

Content brings the files of an app to the device and into memory, protects them in releases and updates them.

Start with [Loading](loading.md), which begins with a whole app that shows a loading screen. A small game needs nothing else of this block, since all its files ship with it. Read the parts on delivery and updates there once a game grows too large to download at once, or once it gets new content after its release. The [content system](content.md) explains what happens inside, for those who run the servers, check the security or work on the engine.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Content system | What a protected release is and how it works: its chunks, shards, cryptography and formats, the content tool and publication, the delivery settings and packs, downloads, updates, the content manager, the store of the browser, the local store, performance and security. | [`content.md`](content.md) |
| Loading | How the code and assets of an app reach the device and memory in development and in a release: startup, autoloads, assets, preload groups, scenes, delivery, caches, what each platform and store ships, updates and keys. | [`loading.md`](loading.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.assets` | Loading the files of the package at once or in the background, preload groups, the cache, the upload budget and the hot reload of assets. | [`lua-api/assets.md`](../lua-api/assets.md) |
| `haylen.content` | Which content plays and which assets are on the device, assets brought down ahead of time, the packs that stores install, and the updates of the content. | [`lua-api/content.md`](../lua-api/content.md) |
