# 🔑 Data and cryptography

This guide explains the classes that a C++ app and a plugin use to protect, check, name and write data: digests, authentication codes, random bytes, encryption, keys, passwords, unique identifiers, Base64 and hexadecimal text, dates, XML and zip files. They are plain classes that any code calls, and a program links only the ones it uses. A script finds the same functions in the modules `crypto`, `datetime`, `xml` and `zip` of Varn, as [`lua.md`](lua.md#the-modules-of-varn) lists.

## What to use

| Need | Use |
| --- | --- |
| Tell whether a file changed or name it by its content. | `Crypto::digest` |
| Show that a message comes from who shares a key and that nobody changed it. | `Crypto::hmac` and `Crypto::equals` |
| Make a key, a salt or a token that nobody can guess. | `Crypto::randomBytes` |
| Keep data that only the holder of a key reads. | `Crypto::encrypt` and `Crypto::decrypt` |
| Send data that only the owner of an RSA key reads. | `Crypto::rsaEncryptPublic` |
| Turn a password into a key. | `Crypto::pbkdf2` |
| Make several keys from one. | `Crypto::hkdf` |
| Store the password of an account. | `Crypto::hashPassword` and `Crypto::verifyPassword` |
| Name a record, a session or a file. | `Uuid::makeV4` and `Uuid::makeV7` |
| Write bytes as text. | `Base64` and `Hex` |
| Store, compare and count with dates. | `DateTime` |
| Read or write the XML of another program or service. | `Xml` |
| Open a downloaded zip file or pack files into one. | `io::ZipFile` |

Every function runs on any thread. Bytes travel as `std::vector<std::uint8_t>` and views of them, and `Crypto::toBytes` gives the bytes of a text without a copy. A function of `Crypto` that cannot answer throws `std::runtime_error` with the reason, such as a key of the wrong size.

The hash `core::Fnv1a` and the generator `math::Random` are fast and protect nothing. Use them for the keys of a cache and for play, and `Crypto` where anyone could gain from a guess.

## Digests

A digest is a short fingerprint of data. The same data always gives the same digest, and any change gives another one. The algorithms are `Sha1`, `Sha224`, `Sha256`, `Sha384` and `Sha512` of `Crypto::Algorithm`. Take `Sha256` for new work. `Sha1` is there only for protocols that ask for it, since people can make two files with one digest of it.

<!-- example
#include "haylen/io/Package.hpp"
void example(const haylen::io::Package& package)
-->
```cpp
#include "haylen/core/Crypto.hpp"
#include "haylen/core/Hex.hpp"

using haylen::core::Crypto;
using haylen::core::Hex;

// Names a downloaded map by its content, such as "ba7816bf...".
const std::vector<std::uint8_t> map = package.read("content/maps/harbor.json");
const std::string name = Hex::encode(Crypto::digest(Crypto::Algorithm::Sha256, map));
```

## Authentication codes

An authentication code is a digest that needs a key. A server and an app that share a key check with it that a message is genuine.

```cpp
// Signs a score, so the server refuses one that did not come from the app.
const std::string score = "player=7;score=1200";
const std::vector<std::uint8_t> code = Crypto::hmac(Crypto::Algorithm::Sha256, sessionKey, Crypto::toBytes(score));
request.headers.emplace_back("X-Signature", Hex::encode(code));
```

Check a code that arrives with `Crypto::equals` and never with `==`. The operator stops at the first byte that differs, so the time it takes tells an attacker how much of the code is right. The function always reads every byte.

```cpp
// Takes a message only with the code that the key gives it.
const std::optional<std::vector<std::uint8_t>> received = Hex::decode(signature);
const bool genuine = received && Crypto::equals(code, *received);
```

## Encryption

The function `encrypt` uses AES-256-GCM, which hides the data and also shows any change to it. The key has `Crypto::kKeySize` bytes, 32. The answer holds everything that `decrypt` needs besides the key, and the same data encrypts to other bytes each time.

```cpp
// Keeps a note that only this key opens.
const std::vector<std::uint8_t> key = Crypto::randomBytes(Crypto::kKeySize);
const std::vector<std::uint8_t> sealed = Crypto::encrypt(key, Crypto::toBytes("Meet at the lighthouse."));

// Throws for another key and for data that anyone changed.
const std::vector<std::uint8_t> note = Crypto::decrypt(key, sealed);
```

A key that sits in the code or in a file next to the data protects nothing. Take it from a password, from a server or from the key storage of the system through a plugin.

The function `rsaEncryptPublic` encrypts for the owner of an RSA key, whose public half is a text in the PEM form. It takes only a few hundred bytes, so apps send a fresh key with it and encrypt the data with that key.

```cpp
const std::vector<std::uint8_t> sealedKey = Crypto::rsaEncryptPublic(serverPublicKey, key);
```

The content of a protected release has keys and cryptography of its own, which [`../content/content.md`](../content/content.md) describes and which no app calls.

## Keys and passwords

People choose short passwords, so a key comes from a password through `pbkdf2`, which repeats its work to slow down whoever tries many. The salt is random, not secret, and stays next to the data. The function `hkdf` derives one key for each purpose from a key that is random already, and is fast.

The functions `hashPassword` and `verifyPassword` keep the password of an account. The hash is a text that carries its salt and its costs, so storing it is enough.

These functions are slow by design. Run them on the task pool with `core::JobSystem::run`, whose completion comes back on the frame thread and never reaches an owner that ended:

```cpp
#include "haylen/core/Crypto.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"

class LoginScreen final {
  public:
    void check(haylen::core::Engine& engine, std::string password, std::string stored) {
        // clang-format off
        engine.getJobs().run([password = std::move(password), stored = std::move(stored)] { return haylen::core::Crypto::verifyPassword(password, stored); },
            [this](const haylen::core::Result<bool>& result) { open = result.isOk() && result.getValue(); },
            {.owner = lifetime.getLifetime()});
        // clang-format on
    }

  private:
    bool open = false;
    haylen::core::LifetimeSource lifetime;
};
```

## Unique identifiers

A UUID names something without asking a server. Version 4 is all random and tells nothing about its origin. Version 7 starts with the time, so its texts sort by the order in which they were made, as a database and a list of saves want. Neither is a secret.

```cpp
#include "haylen/core/Uuid.hpp"

const std::string device = haylen::core::Uuid::makeV4();
const std::string save = "saves/" + haylen::core::Uuid::makeV7() + ".json";
```

## Bytes as text

JSON and addresses hold text alone. `Base64` writes three bytes as four characters and `Hex` one byte as two digits, which people compare more easily. Both decoders answer nothing for a text that is not theirs.

<!-- example
void show(const std::vector<std::uint8_t>& picture);
void example(const std::vector<std::uint8_t>& thumbnail)
-->
```cpp
#include "haylen/core/Base64.hpp"
#include "haylen/core/Crypto.hpp"

using haylen::core::Base64;
using haylen::core::Crypto;

const std::string text = Base64::encode(thumbnail);
if (const std::optional<std::vector<std::uint8_t>> bytes = Base64::decode(text)) {
    show(*bytes);
}

// The alphabet for addresses and file names, without padding.
const std::string token = Base64::encode(Crypto::randomBytes(24), Base64::Alphabet::Url);
```

## Dates

A `DateTime` is one moment, kept in UTC with the precision of a millisecond. Moments compare with `<` and `==`, wherever they came from. The functions `fromMillis`, `fromSeconds`, `fromFields` and `parse` make one from what a server, a file or a calendar gives, and `toIso` writes it as ISO 8601, the form that most services read.

<!-- example
void openChest();
void example(const haylen::core::DateTime& eventEnd)
-->
```cpp
#include "haylen/core/DateTime.hpp"

using haylen::core::DateTime;

// A chest that opens again one day after the last time.
const DateTime opened = DateTime::parse("2026-06-21T09:30:00-03:00");
const DateTime ready = opened.add({.days = 1});
if (DateTime::now() >= ready) {
    openChest();
}

// The days that the event still lasts and the text for the server, "2026-06-22T12:30:00Z".
const std::int64_t daysLeft = eventEnd.since(DateTime::now(), DateTime::Unit::Day);
const std::string text = ready.toIso();
```

Months and years follow the calendar, so one month after January 31 is the last day of February. The functions `startOf` and `endOf` give the edges of a day, a week or a month in UTC. A text or a field that names no moment, such as February 30, throws `std::runtime_error`.

An offset is the distance of a wall clock from UTC in minutes, such as `-180` in São Paulo. The function `getFields` tells what that clock shows. The function `format` writes a date by a pattern such as `%Y-%m-%d`, with English names, for file names and logs. For the dates that people read, use the formatter of [`localization.md`](localization.md), which takes `getSeconds` and writes in their language and time zone.

The clock of a device is in the hands of its owner. A reward that must not open early asks a server for the time.

## XML

The class `Xml` reads a document into a tree of nodes and writes a tree back. A node has a name, its attributes in their order, its children and the text directly inside it.

<!-- example
struct Response {
    std::string body;
};
void addNews(const std::string& id, const std::string& title);
void example(const Response& response)
-->
```cpp
#include "haylen/core/Xml.hpp"

using haylen::core::Xml;

const Xml::Node feed = Xml::parse(response.body);
for (const Xml::Node& item : feed.children) {
    const std::string* id = item.findAttribute("id");
    const Xml::Node* title = item.findChild("title");
    if (id != nullptr && title != nullptr) {
        addNews(*id, title->text.value_or(""));
    }
}

// Writes on lines of their own, with two spaces for each level.
const std::string text = Xml::write({.name = "scores", .children = {{.name = "score", .attributes = {{"player", "7"}}, .text = "1200"}}}, 2);
```

A document from a stranger is safe to read. The reader opens no file and no address that a document names, and refuses elements that nest deeper than `Xml::kMaxDepth`. A text that is no valid XML throws `std::runtime_error` with the reason. For the files of your own app, JSON is simpler, as `core::Json` reads and writes it.

## Zip files

The class `io::ZipFile` lists, extracts and writes zip files on the disk, such as a download with new levels or a backup. The package of the app needs none of it, since `io::Package` reads its files.

The functions wait for the disk, so the frame thread calls the forms with the suffix `Async`. They run on the I/O pool and answer on the frame thread, unless their owner ended first.

<!-- example
struct Levels {
    haylen::core::LifetimeSource lifetime;
    void example(haylen::core::Engine& engine, const std::filesystem::path& download, const std::filesystem::path& folder, const std::filesystem::path& backup, const std::filesystem::path& saves);
    void showMessage(const std::string& message);
    void openLevels();
};
void Levels::example(haylen::core::Engine& engine, const std::filesystem::path& download, const std::filesystem::path& folder, const std::filesystem::path& backup, const std::filesystem::path& saves)
-->
```cpp
#include "haylen/io/ZipFile.hpp"

using haylen::core::Result;
using haylen::io::ZipFile;

// clang-format off
ZipFile::extractAsync(engine.getJobs(), download, folder, [this](const Result<void>& extracted) {
    if (!extracted.isOk()) {
        showMessage(extracted.getFailure().message);
        return;
    }
    openLevels();
}, lifetime.getLifetime());
// clang-format on

// On a worker, the plain form throws the same sentence.
ZipFile::create(backup, {{.file = saves / "slot-1.json", .name = "saves/slot-1.json"}});
```

A zip file from the network may be hostile. The function `extract` refuses one whose entry would land outside the folder, has more than 100000 entries or holds more than 2 GiB. The files reach the folder only once every entry was read, so a damaged download changes nothing there. The function `create` replaces an older zip file only once the new one is complete. The function `list` tells what is inside, and the `safe` of an entry is `false` for one that `extract` refuses.

A browser keeps only what the user storage commits. To extract into the folder of `storage::UserStorage::getRoot`, hand the work to its `queue`, which runs it in the order of the other operations and commits it before it answers:

```cpp
// clang-format off
storage.queue([download, folder = storage.getRoot() / "levels"] {
    ZipFile::extract(download, folder);
}, [this](const Result<void>& extracted) { finish(extracted); }, haylen::storage::UserStorage::Durability::Durable, lifetime.getLifetime());
// clang-format on
```

## Where each part works

| Part | Native platforms | Web |
| --- | --- | --- |
| Digests, authentication codes, random bytes, identifiers, `Base64` and `Hex` | Yes | Yes |
| Dates, XML and zip files | Yes | Yes |
| Encryption, RSA, `pbkdf2`, `hkdf` and passwords | Yes | No |

The web build carries no library for the last row, so each of its functions throws there with `HAYLEN_RESULT_UNSUPPORTED` and a sentence that says what to do, such as `The function "Crypto::encrypt" does not work on this platform. Haylen has no encryption, RSA, derived keys or passwords here, as in every browser. Do this part on a server.` A page sends the data to a server over HTTPS, and the server encrypts it or checks the password. A port of Haylen whose platform brings no such library answers the same way.
