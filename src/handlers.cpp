#include "xml/reader.hpp"

namespace xml
{
void ParseSession::installHandlers()
{
    auto handle = parser.get();
    XML_SetUserData(handle, this);
    XML_SetElementHandler(
        handle,
        [](void *ctx, const char *name, const char **attrs) {
            event(ctx, [&](ParseSession &s) {
                s.builder.open(OpeningTag::decode(name, attrs, s.here(), s.options.limits));
            });
        },
        [](void *ctx, const char *name) {
            event(ctx, [&](ParseSession &s) { s.builder.close(name); });
        });
    XML_SetCharacterDataHandler(handle, [](void *ctx, const char *data, int n) {
        event(ctx, [&](ParseSession &s) { s.builder.buffer.extend(data, n, s.here()); });
    });
    XML_SetCdataSectionHandler(
        handle,
        [](void *ctx) {
            event(ctx, [](ParseSession &s) {
                s.builder.flush();
                s.builder.buffer.begin(s.here(), true);
            });
        },
        [](void *ctx) { event(ctx, [](ParseSession &s) { s.builder.flush(); }); });
    XML_SetCommentHandler(handle, [](void *ctx, const char *data) {
        event(ctx,
              [&](ParseSession &s) { s.builder.misc(std::make_unique<Comment>(s.here(), data)); });
    });
    XML_SetProcessingInstructionHandler(handle, [](void *ctx, const char *target,
                                                   const char *data) {
        event(ctx, [&](ParseSession &s) {
            s.builder.misc(std::make_unique<Instruction>(s.here(), QualifiedName{target}, data));
        });
    });
    XML_SetXmlDeclHandler(
        handle, [](void *ctx, const char *version, const char *encoding, int standalone) {
            event(ctx, [&](ParseSession &s) {
                Declaration decl{version, encoding ? encoding : "", standalone, s.here()};
                decl.validate();
                s.builder.document.declaration = std::move(decl);
            });
        });
    XML_SetStartDoctypeDeclHandler(
        handle, [](void *ctx, const char *, const char *, const char *, int) {
            event(ctx, [](ParseSession &s) {
                throw DoctypeError(s.here().describe() + ": DTD не поддерживается");
            });
        });
}
}