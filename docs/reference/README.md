# 📋 Reference

The reference lists the manifests of Haylen, its command line and its plugin contract: every key of `haylen.json` and `plugin.json`, every field of `haylen-sdk.json`, every command of `haylen` and every service of the contract. The guides explain what each one is for and link here, and the [Lua API](../lua-api/README.md) has a reference of its own.

## Pages

| Name | Description | Link |
| --- | --- | --- |
| Commands | Every command of `haylen` with its arguments, options, defaults and the result it prints as JSON. | [`commands.md`](commands.md) |
| Contract | Every service, interface, enum and struct of the plugin contract with its functions, their threads and their errors. | [`contract.md`](contract.md) |
| `haylen.json` | Every key of the manifest of an app with its type, default and meaning, the sections of the generated projects, the entries of plugins and the errors of every value that the engine refuses. | [`haylen-json.md`](haylen-json.md) |
| `haylen-sdk.json` | Every field of the manifest of an engine SDK: its port, the version and revision of the engine, its configuration, its slices with their libraries and its host tools. | [`haylen-sdk-json.md`](haylen-sdk-json.md) |
| `plugin.json` | Every key of the manifest of a native plugin, its parameters, its placeholders and every type of contribution with its fields and how it merges. | [`plugin-json.md`](plugin-json.md) |
