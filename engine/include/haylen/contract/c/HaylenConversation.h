// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `0cac2ce985cdf13fbaa07912f73d88a41e9c856eb26f1ee5dc123528c4cadfc4`.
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

// A function that a plugin or a script adds to the expressions of conversations, which a condition or an assignment calls by its name with its arguments in parentheses, such as `quests.done("find-key")` or `has("lamp", 2)`.
typedef struct HaylenConversationFunctionTable {
    // Answers a call of the function.
    HaylenResult (*call)(void* self, HaylenVariant arguments, HaylenVariant* result, HaylenError* error);
} HaylenConversationFunctionTable;

// A kind of step that a plugin or a script adds to conversations, which a step names by the key of the type with its arguments, such as `{"camera.shot": {"target": "smith"}}`, next to an optional `if`. The walk runs the step in its place, and the type sets variables of the walk by its answer.
typedef struct HaylenConversationStepTypeTable {
    // Runs a step of the type.
    HaylenResult (*run)(void* self, HaylenVariant arguments, HaylenVariant variables, HaylenVariant* result, HaylenError* error);
} HaylenConversationStepTypeTable;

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
    // Returns the name of the node that a walk stands in, or of the last one for a walk that finished. The name stays valid until the walk is released.
    HaylenResult (*getNodeName)(void* self, HaylenHandle walk, HaylenString* result, HaylenError* error);
    // Counts how many times a walk came to a node, such as for a character that greets a person only once.
    HaylenResult (*getVisits)(void* self, HaylenHandle walk, HaylenString node, int64_t* result, HaylenError* error);
    // Goes on from the line that a walk shows, to the next line, the next choices or the end.
    HaylenResult (*advance)(void* self, HaylenHandle walk, HaylenError* error);
    // Takes a choice of those that `getChoices` returned and goes on from it.
    HaylenResult (*choose)(void* self, HaylenHandle walk, uint32_t place, HaylenError* error);
    // Asks the conditions of the choices that a walk offers again, with the variables and the functions of now, such as after the bag of the player changed. The line, the place of the walk and the choices already used up stay as they are. A walk that offers no choices changes nothing.
    HaylenResult (*refreshChoices)(void* self, HaylenHandle walk, bool* result, HaylenError* error);
    // Returns the value of a variable of a walk.
    HaylenResult (*getVariable)(void* self, HaylenHandle walk, HaylenString name, HaylenVariant* result, HaylenError* error);
    // Sets a variable of a walk, which the conditions of the next steps read.
    HaylenResult (*setVariable)(void* self, HaylenHandle walk, HaylenString name, HaylenVariant value, HaylenError* error);
    // Writes the commands of the app that a walk ran since the last call, in the order they ran, and forgets them.
    HaylenResult (*takeCommands)(void* self, HaylenHandle walk, HaylenSink commands, HaylenError* error);
    // Keeps the state of a walk as text, which `restore` takes, so a saved game resumes the conversation where it stood. The commands that `takeCommands` did not take yet are part of it, and the restored walk hands them over first. The text stays valid until the next call of the service.
    HaylenResult (*save)(void* self, HaylenHandle walk, HaylenString* result, HaylenError* error);
} HaylenConversationConversationsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenConversationFunctionsTable`.
static const char HAYLEN_CONVERSATION_FUNCTIONS_SERVICE[] = "haylen.conversation.Functions";

// The functions that plugins and scripts add to the expressions of conversations, which every walk calls by their names while their owners last.
typedef struct HaylenConversationFunctionsTable {
    // Adds a function under a name of letters, digits, `_` and `.` that starts with a letter, such as `quests.done`, under an owner whose end removes it. Fails with `invalid` for another name and for a name that another function takes.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject function, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a function, so an expression that calls it fails with a sentence that names it.
    HaylenResult (*remove)(void* self, HaylenHandle function, HaylenError* error);
} HaylenConversationFunctionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenConversationStepTypesTable`.
static const char HAYLEN_CONVERSATION_STEP_TYPES_SERVICE[] = "haylen.conversation.StepTypes";

// The kinds of steps that plugins and scripts add to conversations, which a step names by their keys while their owners last.
typedef struct HaylenConversationStepTypesTable {
    // Adds a kind of step under a key of the id of its plugin, a dot and a word, such as `camera.shot`, under an owner whose end removes it. Fails with `invalid` for a key without a dot and for a key that another kind takes.
    HaylenResult (*add)(void* self, HaylenString key, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind of step, so a walk that reaches a step of it fails with a sentence that names its key.
    HaylenResult (*remove)(void* self, HaylenHandle type, HaylenError* error);
} HaylenConversationStepTypesTable;

#ifdef __cplusplus
}
#endif
