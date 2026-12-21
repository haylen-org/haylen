// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `67a1384a12bd637d536bbe9c75eea11c03a168621dd540c37c067fd10f3b4a99`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The branching conversations of the app, which the built-in plugin `haylen.conversation` provides: the `conversation` asset of `.conversation` files, and the walks through a conversation that plugins of every language run, each with its line, its choices, its variables and the commands of the app that it ran.

// How a walk starts.
typedef struct HaylenConversationConversationsOptions {
    HaylenStruct header;
    HaylenVariant variables;
    uint64_t seed;
} HaylenConversationConversationsOptions;

// The id of the type of `HaylenConversationConversationsOptions`, the hash of `haylen.conversation.Conversations.Options`.
static const uint64_t HAYLEN_CONVERSATION_CONVERSATIONS_OPTIONS_TYPE = 0x4F5D6AF69E9E3E6FULL;

// The line that a walk shows.
typedef struct HaylenConversationConversationsLine {
    HaylenStruct header;
    HaylenString speaker;
    HaylenString text;
    const HaylenString* tags;
    size_t tagsCount;
} HaylenConversationConversationsLine;

// The id of the type of `HaylenConversationConversationsLine`, the hash of `haylen.conversation.Conversations.Line`.
static const uint64_t HAYLEN_CONVERSATION_CONVERSATIONS_LINE_TYPE = 0x8B0FCB471D2CCCC1ULL;

// A choice that a walk offers.
typedef struct HaylenConversationConversationsChoice {
    HaylenStruct header;
    HaylenString text;
} HaylenConversationConversationsChoice;

// The id of the type of `HaylenConversationConversationsChoice`, the hash of `haylen.conversation.Conversations.Choice`.
static const uint64_t HAYLEN_CONVERSATION_CONVERSATIONS_CHOICE_TYPE = 0x4F8CC1117F3D07A8ULL;

// A command of the app that a walk ran.
typedef struct HaylenConversationConversationsCommand {
    HaylenStruct header;
    HaylenString name;
    HaylenVariant arguments;
} HaylenConversationConversationsCommand;

// The id of the type of `HaylenConversationConversationsCommand`, the hash of `haylen.conversation.Conversations.Command`.
static const uint64_t HAYLEN_CONVERSATION_CONVERSATIONS_COMMAND_TYPE = 0x76D4ACF1E15878C8ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenConversationConversationsTable`.
static const char HAYLEN_CONVERSATION_CONVERSATIONS_SERVICE[] = "haylen.conversation.Conversations";

// The walks through conversations, each one read from the text of a `.conversation` document and ended by `release` or the end of its owner.
typedef struct HaylenConversationConversationsTable {
    // Reads a conversation from the text of its document and starts a walk at a node, which runs to the first line, the first choices or the end.
    HaylenResult (*create)(void* self, HaylenString document, HaylenString node, HaylenOwner owner, const HaylenConversationConversationsOptions* options, HaylenHandle* result, HaylenError* error);
    // Reads a conversation from the text of its document and brings back a walk that `save` kept, where it stood.
    HaylenResult (*restore)(void* self, HaylenString document, HaylenString saved, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Ends a walk.
    HaylenResult (*release)(void* self, HaylenHandle walk, HaylenError* error);
    // Returns the line that a walk shows. The line stays valid until the next call of the service.
    HaylenResult (*getLine)(void* self, HaylenHandle walk, HaylenConversationConversationsLine* result, HaylenError* error);
    // Writes the choices that a walk offers, which their conditions allow, in the order that `choose` takes, or none while the walk shows a line or finished.
    HaylenResult (*getChoices)(void* self, HaylenHandle walk, HaylenSink choices, HaylenError* error);
    // Tells whether a walk reached the end of its conversation.
    HaylenResult (*isFinished)(void* self, HaylenHandle walk, bool* result, HaylenError* error);
    // Goes on from the line that a walk shows, to the next line, the next choices or the end.
    HaylenResult (*advance)(void* self, HaylenHandle walk, HaylenError* error);
    // Takes a choice of those that `getChoices` returned and goes on from it.
    HaylenResult (*choose)(void* self, HaylenHandle walk, uint32_t place, HaylenError* error);
    // Returns the value of a variable of a walk.
    HaylenResult (*getVariable)(void* self, HaylenHandle walk, HaylenString name, HaylenVariant* result, HaylenError* error);
    // Sets a variable of a walk, which the conditions of the next steps read.
    HaylenResult (*setVariable)(void* self, HaylenHandle walk, HaylenString name, HaylenVariant value, HaylenError* error);
    // Writes the commands of the app that a walk ran since the last call, in the order they ran, and forgets them.
    HaylenResult (*takeCommands)(void* self, HaylenHandle walk, HaylenSink commands, HaylenError* error);
    // Keeps the state of a walk as text, which `restore` takes, so a saved game resumes the conversation where it stood. The text stays valid until the next call of the service.
    HaylenResult (*save)(void* self, HaylenHandle walk, HaylenString* result, HaylenError* error);
} HaylenConversationConversationsTable;

#ifdef __cplusplus
}
#endif
