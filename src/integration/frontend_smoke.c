#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _POSIX_C_SOURCE 200809L

#include "cdin/backend.h"
#include "cdin/backend_protocol.h"
#include "cdin/log.h"
#include "cdin/frontend/core/protocol/client.h"
#include "cdin/frontend/core/session/session.h"
#include "cdin/frontend/ui/tui/event_loop.h"
#include "cdin/frontend/ui/tui/input/parser.h"
#include "cdin/frontend/ui/tui/model.h"
#include "cdin/frontend/ui/tui/platform/terminal.h"
#include "cdin/frontend/ui/tui/session.h"
#include "cdin/frontend/ui/tui/tui.h"
#include "cdin/options.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <direct.h>
#include <process.h>
#include <windows.h>
#define CDIN_SMOKE_MKDIR(path) _mkdir(path)
#define CDIN_SMOKE_RMDIR(path) _rmdir(path)
#define CDIN_SMOKE_PROCESS_ID() ((unsigned long)_getpid())
#else
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define CDIN_SMOKE_MKDIR(path) mkdir((path), 0700)
#define CDIN_SMOKE_RMDIR(path) rmdir(path)
#define CDIN_SMOKE_PROCESS_ID() ((unsigned long)getpid())
#endif
#include <time.h>

#ifndef CDIN_DEFAULT_RUNTIME_ROOT
#define CDIN_DEFAULT_RUNTIME_ROOT "./lua"
#endif

#define CDIN_SMOKE_FRAME_BYTES CDIN_FRONTEND_PROTOCOL_DEFAULT_MAX_FRAME_BYTES
#define CDIN_SMOKE_FRAME_CAPACITY (CDIN_SMOKE_FRAME_BYTES + CDIN_FRONTEND_PROTOCOL_FRAME_PREFIX_BYTES)

typedef struct cdin_inproc_transport {
    cdin_backend *backend;
    cdin_backend_frontend *frontend;
    uint8_t *incoming;
    size_t incoming_length;
    size_t incoming_expected;
    uint8_t *outgoing;
    size_t outgoing_length;
    size_t outgoing_offset;
    uint64_t outgoing_flush_sequence;
    size_t outgoing_message_index;
    cdin_frontend_protocol_message_type outgoing_message_type;
    int outgoing_waiting_ack;
    int expect_duplicate_ime_commit;
    int duplicate_ime_commit_rejected;
    uint64_t expected_duplicate_composition_id;
    cdin_backend_status duplicate_ime_commit_status;
} cdin_inproc_transport;

int cdin_frontend_extensions_load(cdin_backend *backend,
                                  const cdin_options *options,
                                  cdin_log *log,
                                  size_t *out_loaded)
{
    size_t index;
    if (out_loaded != NULL) *out_loaded = 0u;
    if (backend == NULL || options == NULL || log == NULL || log->logger == NULL ||
        out_loaded == NULL) return -1;
    if (options->extension_count != 0u && options->extension_root == NULL) {
        MMLLOG_ERROR(log->logger, "Extension names require an explicit trusted extension root");
        return -1;
    }
    for (index = 0u; index < options->extension_count; index++) {
        const char *name = options->extension_names[index];
        cdin_backend_status status = cdin_backend_extension_load(backend, name);
        if (status != CDIN_BACKEND_OK) {
            MMLLOG_ERROR(log->logger, "Extension load failed name=%s status=%s",
                         name != NULL ? name : "(null)", cdin_backend_status_name(status));
            return -1;
        }
        *out_loaded = index + 1u;
        MMLLOG_INFO(log->logger, "Loaded trusted Runtime extension name=%s", name);
    }
    return 0;
}

int cdin_frontend_extensions_unload(cdin_backend *backend,
                                    const cdin_options *options,
                                    cdin_log *log,
                                    size_t loaded)
{
    int result = 0;
    if (backend == NULL || options == NULL || log == NULL || log->logger == NULL ||
        loaded > options->extension_count) return -1;
    while (loaded != 0u) {
        const char *name = options->extension_names[loaded - 1u];
        cdin_backend_status status = cdin_backend_extension_unload(backend, name);
        if (status != CDIN_BACKEND_OK) {
            MMLLOG_ERROR(log->logger, "Extension unload failed name=%s status=%s",
                         name != NULL ? name : "(null)", cdin_backend_status_name(status));
            result = -1;
        } else {
            MMLLOG_INFO(log->logger, "Unloaded trusted Runtime extension name=%s", name);
        }
        loaded--;
    }
    return result;
}

static int process_inbound_frame(cdin_inproc_transport *transport)
{
    cdin_backend_status status;
    cdin_frontend_protocol_message_view inbound;
    size_t processed = 0u;
    cdin_frontend_protocol_status protocol_status;
    protocol_status = cdin_frontend_protocol_decode_frame(
        transport->incoming, transport->incoming_expected, &inbound, CDIN_SMOKE_FRAME_BYTES);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) return -1;
    if (transport->outgoing_waiting_ack && inbound.type != CDIN_FRONTEND_PROTOCOL_ACK) return -1;
    status = cdin_backend_frontend_receive(
        transport->frontend, transport->incoming, transport->incoming_expected);
    if (status != CDIN_BACKEND_OK) {
        uint64_t composition_id = 0u;
        if (transport->expect_duplicate_ime_commit &&
            inbound.type == CDIN_FRONTEND_PROTOCOL_INPUT_TEXT &&
            cdin_frontend_protocol_payload_get_uint(
                inbound.payload, inbound.payload_length, "composition_id",
                &composition_id) == CDIN_FRONTEND_PROTOCOL_OK &&
            composition_id == transport->expected_duplicate_composition_id) {
            /* A duplicate commit is expected to be rejected by Backend's
             * protocol-state validator. Consume this one negative response so
             * the in-process frame parser remains synchronized for the
             * subsequent read-only document verification. All other failures
             * remain hard transport errors. */
            transport->expect_duplicate_ime_commit = 0;
            transport->duplicate_ime_commit_rejected = 1;
            transport->duplicate_ime_commit_status = status;
            return 0;
        }
        return -1;
    }
    status = cdin_backend_pump(transport->backend, 64u, &processed);
    if (status != CDIN_BACKEND_OK) return -1;
    if (transport->outgoing_waiting_ack) {
        transport->outgoing_waiting_ack = 0;
        transport->outgoing_message_index = 0u;
    }
    return 0;
}

static ptrdiff_t cdin_inproc_write(void *context, const uint8_t *bytes, size_t length)
{
    cdin_inproc_transport *transport = (cdin_inproc_transport *)context;
    size_t consumed = 0u;
    if (transport == NULL || (bytes == NULL && length != 0u)) return -1;

    while (consumed < length) {
        size_t target = transport->incoming_expected == 0u
            ? 4u : transport->incoming_expected;
        size_t available;
        size_t amount;
        if (transport->incoming_length >= target) return -1;
        available = target - transport->incoming_length;
        amount = length - consumed;
        if (amount > available) amount = available;
        memcpy(transport->incoming + transport->incoming_length, bytes + consumed, amount);
        transport->incoming_length += amount;
        consumed += amount;

        if (transport->incoming_expected == 0u && transport->incoming_length == 4u) {
            size_t body_length =
                ((size_t)transport->incoming[0] << 24) |
                ((size_t)transport->incoming[1] << 16) |
                ((size_t)transport->incoming[2] << 8) |
                (size_t)transport->incoming[3];
            if (body_length == 0u || body_length > CDIN_SMOKE_FRAME_BYTES) return -1;
            transport->incoming_expected =
                body_length + CDIN_FRONTEND_PROTOCOL_FRAME_PREFIX_BYTES;
        }
        if (transport->incoming_expected != 0u &&
            transport->incoming_length == transport->incoming_expected) {
            if (process_inbound_frame(transport) != 0) return -1;
            transport->incoming_length = 0u;
            transport->incoming_expected = 0u;
        }
    }
    return (ptrdiff_t)length;
}

static ptrdiff_t cdin_inproc_read(void *context, uint8_t *buffer, size_t length)
{
    cdin_inproc_transport *transport = (cdin_inproc_transport *)context;
    cdin_backend_message message;
    cdin_backend_status status;
    size_t pending;
    size_t available;
    size_t amount;
    if (transport == NULL || (buffer == NULL && length != 0u)) return -1;
    if (length == 0u || transport->outgoing_waiting_ack) return 0;

    if (transport->outgoing_offset == transport->outgoing_length) {
        transport->outgoing_offset = 0u;
        transport->outgoing_length = 0u;
        pending = cdin_backend_frontend_pending(transport->frontend);
        if (transport->outgoing_message_index >= pending) return 0;
        status = cdin_backend_frontend_message_at(
            transport->frontend, transport->outgoing_message_index, &message);
        if (status != CDIN_BACKEND_OK) return -1;
        transport->outgoing_flush_sequence = message.flush_sequence;
        transport->outgoing_message_type = (cdin_frontend_protocol_message_type)message.type;
        status = cdin_backend_frontend_encode_message(
            transport->frontend, transport->outgoing_message_index, transport->outgoing,
            CDIN_SMOKE_FRAME_CAPACITY, &transport->outgoing_length);
        if (status != CDIN_BACKEND_OK) return -1;
    }

    available = transport->outgoing_length - transport->outgoing_offset;
    amount = length < available ? length : available;
    memcpy(buffer, transport->outgoing + transport->outgoing_offset, amount);
    transport->outgoing_offset += amount;
    if (transport->outgoing_offset == transport->outgoing_length) {
        if (transport->outgoing_message_type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
            if (transport->outgoing_flush_sequence == 0u) return -1;
            transport->outgoing_waiting_ack = 1;
        } else if (transport->outgoing_flush_sequence == 0u) {
            status = cdin_backend_frontend_consume_control_message(transport->frontend);
            if (status != CDIN_BACKEND_OK) return -1;
            transport->outgoing_message_index = 0u;
        } else {
            transport->outgoing_message_index++;
        }
        transport->outgoing_offset = 0u;
        transport->outgoing_length = 0u;
    }
    return (ptrdiff_t)amount;
}


/* Drain exactly one atomic Backend-to-Frontend flush group. Every group is
 * acknowledged through the public Frontend session API before the next event
 * is sent, so the smoke test exercises the real queue/ACK backpressure path. */
static int drain_frontend_batch_ex(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *expected_scope,
    char *out_view_id,
    size_t out_view_id_capacity,
    uint64_t *out_version,
    uint8_t *out_line_bytes,
    size_t out_line_capacity,
    size_t *out_line_length,
    uint64_t *out_layout_revision)
{
    size_t attempt;
    int saw_flush = 0;
    int saw_lines = 0;
    if (transport == NULL || session == NULL || expected_scope == NULL ||
        cdin_backend_frontend_pending(transport->frontend) == 0u) return -1;
    if (out_view_id != NULL && out_view_id_capacity != 0u) out_view_id[0] = '\0';
    if (out_version != NULL) *out_version = 0u;
    if (out_line_length != NULL) *out_line_length = 0u;
    if (out_layout_revision != NULL) *out_layout_revision = 0u;

    for (attempt = 0u; attempt < 256u; attempt++) {
        cdin_frontend_protocol_message_view message;
        cdin_frontend_protocol_status protocol_status =
            cdin_frontend_session_receive(session, &message);
        if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) return -1;

        if (message.type == CDIN_FRONTEND_PROTOCOL_ERROR) return -1;

        if (message.type == CDIN_FRONTEND_PROTOCOL_UI_LAYOUT) {
            if (out_layout_revision != NULL &&
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "revision",
                    out_layout_revision) != CDIN_FRONTEND_PROTOCOL_OK) {
                return -1;
            }
        } else if (message.type == CDIN_FRONTEND_PROTOCOL_VIEW_INVALIDATE) {
            size_t view_id_length = 0u;
            if (out_view_id != NULL && out_view_id_capacity != 0u &&
                cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "view_id",
                    out_view_id, out_view_id_capacity, &view_id_length) != CDIN_FRONTEND_PROTOCOL_OK) {
                return -1;
            }
            if (out_version != NULL &&
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "version",
                    out_version) != CDIN_FRONTEND_PROTOCOL_OK) {
                return -1;
            }
        } else if (message.type == CDIN_FRONTEND_PROTOCOL_VIEW_LINES) {
            const uint8_t *array = NULL;
            size_t array_length = 0u;
            size_t line_count = 0u;
            size_t line_index;
            if (out_line_bytes == NULL || out_line_length == NULL ||
                cdin_frontend_protocol_payload_get_raw(
                    message.payload, message.payload_length, "lines",
                    &array, &array_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                cdin_frontend_protocol_array_count(array, array_length, &line_count) !=
                    CDIN_FRONTEND_PROTOCOL_OK) {
                return -1;
            }
            for (line_index = 0u; line_index < line_count; line_index++) {
                const uint8_t *line_map = NULL;
                size_t line_map_length = 0u;
                const uint8_t *bytes = NULL;
                size_t bytes_length = 0u;
                if (cdin_frontend_protocol_array_get_raw(
                        array, array_length, line_index,
                        &line_map, &line_map_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                    cdin_frontend_protocol_payload_get_bytes(
                        line_map, line_map_length, "bytes", &bytes,
                        &bytes_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                    bytes_length > out_line_capacity - *out_line_length) {
                    return -1;
                }
                if (bytes_length != 0u) {
                    memcpy(out_line_bytes + *out_line_length, bytes, bytes_length);
                    *out_line_length += bytes_length;
                }
            }
            saw_lines = 1;
        } else if (message.type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
            char scope[16];
            size_t scope_length = 0u;
            uint64_t flush_sequence = 0u;
            if (cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "scope",
                    scope, sizeof(scope), &scope_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                strcmp(scope, expected_scope) != 0 ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "sequence",
                    &flush_sequence) != CDIN_FRONTEND_PROTOCOL_OK ||
                flush_sequence == 0u ||
                cdin_frontend_session_ack(session, flush_sequence) !=
                    CDIN_FRONTEND_PROTOCOL_OK) {
                return -1;
            }
            saw_flush = 1;
            if (cdin_backend_frontend_pending(transport->frontend) == 0u) {
                if (out_line_bytes != NULL && !saw_lines) return -1;
                return 0;
            }
        }
    }
    (void)saw_flush;
    return -1;
}

static int drain_frontend_batch(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *expected_scope,
    char *out_view_id,
    size_t out_view_id_capacity,
    uint64_t *out_version,
    uint8_t *out_line_bytes,
    size_t out_line_capacity,
    size_t *out_line_length)
{
    return drain_frontend_batch_ex(
        transport, session, expected_scope, out_view_id, out_view_id_capacity,
        out_version, out_line_bytes, out_line_capacity, out_line_length, NULL);
}

static int send_command_and_drain_layout(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *name,
    const char *path,
    char *view_id,
    size_t view_id_capacity,
    uint64_t *version,
    uint64_t *layout_revision)
{
    if (cdin_frontend_session_request_command(session, name, path) !=
        CDIN_FRONTEND_PROTOCOL_OK) return -1;
    return drain_frontend_batch_ex(
        transport, session, "snapshot", view_id, view_id_capacity, version,
        NULL, 0u, NULL, layout_revision);
}

static int drain_pane_splitter_result(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    uint64_t expected_request_id,
    const char *expected_status,
    uint64_t expected_layout_revision)
{
    size_t attempt;
    int saw_result = 0;
    int saw_flush = 0;
    if (transport == NULL || session == NULL || expected_status == NULL ||
        cdin_backend_frontend_pending(transport->frontend) == 0u) return -1;

    for (attempt = 0u; attempt < 256u; attempt++) {
        cdin_frontend_protocol_message_view message;
        if (cdin_frontend_session_receive(session, &message) !=
            CDIN_FRONTEND_PROTOCOL_OK) return -1;
        if (message.type == CDIN_FRONTEND_PROTOCOL_ERROR) return -1;
        if (message.type == CDIN_FRONTEND_PROTOCOL_PANE_SPLITTER_RESULT) {
            char status[32];
            size_t status_length = 0u;
            uint64_t request_id = 0u;
            uint64_t layout_revision = 0u;
            if (cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "status",
                    status, sizeof(status), &status_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                status_length == 0u ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "request_id",
                    &request_id) != CDIN_FRONTEND_PROTOCOL_OK ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "layout_revision",
                    &layout_revision) != CDIN_FRONTEND_PROTOCOL_OK ||
                request_id != expected_request_id ||
                strcmp(status, expected_status) != 0 ||
                layout_revision != expected_layout_revision) {
                return -1;
            }
            saw_result = 1;
        } else if (message.type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
            char scope[16];
            size_t scope_length = 0u;
            uint64_t sequence = 0u;
            if (cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "scope",
                    scope, sizeof(scope), &scope_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                scope_length != 8u || memcmp(scope, "response", 8u) != 0 ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "sequence",
                    &sequence) != CDIN_FRONTEND_PROTOCOL_OK ||
                sequence == 0u ||
                cdin_frontend_session_ack(session, sequence) !=
                    CDIN_FRONTEND_PROTOCOL_OK) {
                return -1;
            }
            saw_flush = 1;
            if (cdin_backend_frontend_pending(transport->frontend) == 0u) {
                return saw_result && saw_flush ? 0 : -1;
            }
        }
    }
    return -1;
}

static int send_command_and_drain(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *name,
    const char *path,
    char *view_id,
    size_t view_id_capacity,
    uint64_t *version)
{
    if (cdin_frontend_session_request_command(session, name, path) !=
        CDIN_FRONTEND_PROTOCOL_OK) return -1;
    return drain_frontend_batch(transport, session, "snapshot",
                                view_id, view_id_capacity, version,
                                NULL, 0u, NULL);
}

static int send_key_and_drain(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *key,
    uint32_t modifiers,
    uint64_t *version)
{
    if (cdin_frontend_session_send_key(session, key, modifiers, "press") !=
        CDIN_FRONTEND_PROTOCOL_OK) return -1;
    return drain_frontend_batch(transport, session, "snapshot",
                                NULL, 0u, version, NULL, 0u, NULL);
}

static int verify_saved_bytes(const char *path, const uint8_t *expected,
                              size_t expected_length)
{
    FILE *file = fopen(path, "rb");
    uint8_t bytes[64];
    size_t count;
    int equal;
    if (file == NULL) return 0;
    count = fread(bytes, 1u, sizeof(bytes), file);
    equal = count == expected_length &&
        (count == 0u || memcmp(bytes, expected, count) == 0) &&
        fgetc(file) == EOF && !ferror(file);
    if (fclose(file) != 0) equal = 0;
    return equal;
}

static int write_fixture_file(const char *path, const uint8_t *bytes, size_t length)
{
    FILE *file;
    int result = 0;
    if (path == NULL || bytes == NULL || length == 0u) return -1;
    file = fopen(path, "wb");
    if (file == NULL) return -1;
    if (fwrite(bytes, 1u, length, file) != length || fflush(file) != 0) result = -1;
    if (fclose(file) != 0) result = -1;
    return result;
}

static int consume_protocol_error_flush(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session)
{
    unsigned int attempt;
    if (transport == NULL || session == NULL) return -1;
    /* Control errors are ungrouped (flush_sequence == 0). Snapshot/response
     * errors are followed by their public ui.flush marker; its sequence is
     * decoded from the Protocol payload, then ACKed through the public API. */
    if (transport->outgoing_flush_sequence == 0u) {
        return cdin_backend_frontend_pending(transport->frontend) == 0u ? 0 : -1;
    }
    for (attempt = 0u; attempt < 64u; attempt++) {
        cdin_frontend_protocol_message_view message;
        uint64_t sequence = 0u;
        if (cdin_frontend_session_receive(session, &message) !=
            CDIN_FRONTEND_PROTOCOL_OK) {
            return -1;
        }
        if (message.type != CDIN_FRONTEND_PROTOCOL_UI_FLUSH) continue;
        if (cdin_frontend_protocol_payload_get_uint(
                message.payload, message.payload_length, "sequence", &sequence) !=
                CDIN_FRONTEND_PROTOCOL_OK ||
            sequence == 0u ||
            cdin_frontend_session_ack(session, sequence) != CDIN_FRONTEND_PROTOCOL_OK) {
            return -1;
        }
        return cdin_backend_frontend_pending(transport->frontend) == 0u ? 0 : -1;
    }
    return -1;
}

static int expect_protocol_error(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *command,
    const char *path)
{
    cdin_frontend_protocol_message_view message;
    if (transport == NULL || session == NULL || command == NULL ||
        cdin_frontend_session_request_command(session, command, path) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_receive(session, &message) != CDIN_FRONTEND_PROTOCOL_OK ||
        message.type != CDIN_FRONTEND_PROTOCOL_ERROR) {
        return -1;
    }
    return consume_protocol_error_flush(transport, session);
}

static int expect_key_protocol_error(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    const char *key,
    uint32_t modifiers)
{
    cdin_frontend_protocol_message_view message;
    if (transport == NULL || session == NULL || key == NULL ||
        cdin_frontend_session_send_key(session, key, modifiers, "press") !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_receive(session, &message) != CDIN_FRONTEND_PROTOCOL_OK ||
        message.type != CDIN_FRONTEND_PROTOCOL_ERROR) {
        return -1;
    }
    return consume_protocol_error_flush(transport, session);
}

static int cdin_frontend_file_fixture_smoke(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    cdin_log *log)
{
    static const uint8_t bom_lf[] = {
        0xefu, 0xbbu, 0xbfu, 'a', 'l', 'p', 'h', 'a', '\n', 'b', 'e', 't', 'a', '\n'
    };
    static const uint8_t lf_only[] = {
        'o', 'n', 'e', '\n', 't', 'w', 'o', '\n', 't', 'h', 'r', 'e', 'e'
    };
    static const uint8_t mixed_eol[] = {
        0xefu, 0xbbu, 0xbfu, 'x', '\r', '\n', 'y', '\n', 'z', '\r', 'w'
    };
    static const struct {
        const char *name;
        const uint8_t *bytes;
        size_t length;
    } fixtures[] = {
        { "bom-lf", bom_lf, sizeof(bom_lf) },
        { "lf-only", lf_only, sizeof(lf_only) },
        { "mixed-eol", mixed_eol, sizeof(mixed_eol) },
    };
    uint8_t returned[64];
    char path[128];
    char view_id[64];
    uint64_t version;
    size_t returned_length;
    size_t index;
    unsigned long process_id = CDIN_SMOKE_PROCESS_ID();

    for (index = 0u; index < sizeof(fixtures) / sizeof(fixtures[0]); index++) {
        (void)snprintf(path, sizeof(path), "cdin-smoke-%s-%lu.bin",
                       fixtures[index].name, process_id);
        (void)remove(path);
        if (write_fixture_file(path, fixtures[index].bytes, fixtures[index].length) != 0) {
            MMLLOG_ERROR(log->logger, "Could not create %s fixture", fixtures[index].name);
            (void)remove(path);
            return -1;
        }
        view_id[0] = '\0';
        version = 0u;
        if (send_command_and_drain(transport, session, "document.open",
                                   path, view_id, sizeof(view_id), &version) != 0 ||
            view_id[0] == '\0') {
            MMLLOG_ERROR(log->logger, "Runtime could not open %s fixture", fixtures[index].name);
            (void)remove(path);
            return -1;
        }
        returned_length = 0u;
        memset(returned, 0, sizeof(returned));
        if (cdin_frontend_session_request_lines(session, view_id, 0u, 16u, version) !=
                CDIN_FRONTEND_PROTOCOL_OK ||
            drain_frontend_batch(transport, session, "response",
                                 NULL, 0u, NULL, returned, sizeof(returned),
                                 &returned_length) != 0 ||
            returned_length != fixtures[index].length ||
            memcmp(returned, fixtures[index].bytes, fixtures[index].length) != 0) {
            MMLLOG_ERROR(log->logger, "Byte-exact %s fixture read failed", fixtures[index].name);
            (void)remove(path);
            return -1;
        }
        if (send_key_and_drain(transport, session, "s",
                               CDIN_FRONTEND_MOD_CTRL, &version) != 0 ||
            !verify_saved_bytes(path, fixtures[index].bytes, fixtures[index].length)) {
            MMLLOG_ERROR(log->logger, "Byte-exact %s fixture save failed", fixtures[index].name);
            (void)remove(path);
            return -1;
        }
        if (send_command_and_drain(transport, session, "document.close",
                                   NULL, NULL, 0u, NULL) != 0) {
            MMLLOG_ERROR(log->logger, "Could not close %s fixture document", fixtures[index].name);
            (void)remove(path);
            return -1;
        }
        (void)remove(path);
    }
    MMLLOG_INFO(log->logger,
                "Frontend file fixture smoke passed: BOM, LF-only and mixed CRLF/LF/CR byte preservation");
    return 0;
}

static int cdin_frontend_filesystem_failure_smoke(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    cdin_log *log)
{
    static const uint8_t recovery_bytes[] = "recoverable";
    uint8_t returned[64];
    char missing_path[128];
    char directory_path[128];
    char recovery_path[128];
    char view_id[64];
    uint64_t version = 0u;
    size_t returned_length = 0u;
    unsigned long process_id = CDIN_SMOKE_PROCESS_ID();
    int directory_created = 0;

    (void)snprintf(missing_path, sizeof(missing_path),
                   "cdin-smoke-missing-%lu.bin", process_id);
    (void)snprintf(directory_path, sizeof(directory_path),
                   "cdin-smoke-save-target-%lu", process_id);
    (void)snprintf(recovery_path, sizeof(recovery_path),
                   "cdin-smoke-recovered-%lu.bin", process_id);
    (void)remove(missing_path);
    (void)remove(recovery_path);
    (void)CDIN_SMOKE_RMDIR(directory_path);

    if (expect_protocol_error(transport, session, "document.open", missing_path) != 0) {
        MMLLOG_ERROR(log->logger, "Missing-file open did not return a Protocol error");
        goto fail;
    }
    if (CDIN_SMOKE_MKDIR(directory_path) != 0) {
        MMLLOG_ERROR(log->logger, "Could not create directory save-failure fixture");
        goto fail;
    }
    directory_created = 1;
    view_id[0] = '\0';
    if (send_command_and_drain(transport, session, "document.new",
                               directory_path, view_id, sizeof(view_id), &version) != 0 ||
        view_id[0] == '\0' ||
        cdin_frontend_session_send_text(session, recovery_bytes,
                                        sizeof(recovery_bytes) - 1u) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(transport, session, "snapshot",
                             NULL, 0u, &version, NULL, 0u, NULL) != 0) {
        MMLLOG_ERROR(log->logger, "Could not prepare a path-backed document for failed save");
        goto fail;
    }
    if (expect_key_protocol_error(transport, session, "s",
                                  CDIN_FRONTEND_MOD_CTRL) != 0) {
        MMLLOG_ERROR(log->logger, "Saving to an existing directory did not return a Protocol error");
        goto fail;
    }

    /* A failed atomic commit must not damage the canonical in-memory bytes. */
    memset(returned, 0, sizeof(returned));
    returned_length = 0u;
    if (cdin_frontend_session_request_lines(session, view_id, 0u, 4u, version) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(transport, session, "response",
                             NULL, 0u, NULL, returned, sizeof(returned),
                             &returned_length) != 0 ||
        returned_length != sizeof(recovery_bytes) - 1u ||
        memcmp(returned, recovery_bytes, returned_length) != 0) {
        MMLLOG_ERROR(log->logger, "Failed save changed or invalidated the canonical document");
        goto fail;
    }
    if (send_command_and_drain(transport, session, "document.save",
                               recovery_path, NULL, 0u, NULL) != 0 ||
        !verify_saved_bytes(recovery_path, recovery_bytes, sizeof(recovery_bytes) - 1u)) {
        MMLLOG_ERROR(log->logger, "Document could not recover with a subsequent valid atomic save");
        goto fail;
    }
    if (send_command_and_drain(transport, session, "document.close",
                               NULL, NULL, 0u, NULL) != 0) {
        MMLLOG_ERROR(log->logger, "Could not close document after recovering failed save");
        goto fail;
    }
    (void)remove(recovery_path);
    (void)CDIN_SMOKE_RMDIR(directory_path);
    MMLLOG_INFO(log->logger,
                "Frontend filesystem failure smoke passed: missing read, failed atomic commit, intact bytes and successful recovery");
    return 0;

fail:
    (void)remove(recovery_path);
    if (directory_created) (void)CDIN_SMOKE_RMDIR(directory_path);
    return -1;
}

/*
 * Exercise the product path across Frontend Protocol -> Backend owner-thread
 * queue -> Runtime command/keymap dispatch -> Kernel document -> Backend
 * filesystem. The final bytes are independently read from the saved file and
 * then fetched again through the public version-pinned view.request_lines API.
 */
static int cdin_frontend_document_smoke(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    cdin_log *log)
{
    static const uint8_t paste_bytes[] = { 0x00u, 0xffu, '\r', '\n', 'B' };
    static const uint8_t expected_bytes[] = { 'A', 0x00u, 0xffu, '\r', '\n', 'B' };
    uint8_t returned_bytes[64];
    char path[128];
    char view_id[64];
    uint64_t version = 0u;
    size_t returned_length = 0u;
    unsigned long process_id = CDIN_SMOKE_PROCESS_ID();
    int result = -1;

    (void)snprintf(path, sizeof(path), "cdin-smoke-document-%lu.bin", process_id);
    (void)remove(path);
    view_id[0] = '\0';

    if (send_command_and_drain(transport, session, "document.new",
                               path, view_id, sizeof(view_id), &version) != 0 ||
        view_id[0] == '\0') {
        MMLLOG_ERROR(log->logger, "Runtime document.new did not publish a focused view");
        goto cleanup;
    }

    if (cdin_frontend_session_send_text(session, (const uint8_t *)"A", 1u) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(transport, session, "snapshot",
                             NULL, 0u, &version, NULL, 0u, NULL) != 0) {
        MMLLOG_ERROR(log->logger, "Frontend input.text did not reach Runtime");
        goto cleanup;
    }
    if (cdin_frontend_session_send_paste(session, paste_bytes, sizeof(paste_bytes)) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(transport, session, "snapshot",
                             NULL, 0u, &version, NULL, 0u, NULL) != 0) {
        MMLLOG_ERROR(log->logger, "Frontend input.paste did not reach Runtime");
        goto cleanup;
    }

    if (send_key_and_drain(transport, session, "z", CDIN_FRONTEND_MOD_CTRL, &version) != 0 ||
        send_key_and_drain(transport, session, "z", CDIN_FRONTEND_MOD_CTRL, &version) != 0 ||
        send_key_and_drain(transport, session, "z",
            CDIN_FRONTEND_MOD_CTRL | CDIN_FRONTEND_MOD_SHIFT, &version) != 0 ||
        send_key_and_drain(transport, session, "z",
            CDIN_FRONTEND_MOD_CTRL | CDIN_FRONTEND_MOD_SHIFT, &version) != 0) {
        MMLLOG_ERROR(log->logger, "Runtime undo/redo keymap dispatch failed");
        goto cleanup;
    }

    if (cdin_frontend_session_request_lines(session, view_id, 0u, 2u, version) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(transport, session, "response",
                             NULL, 0u, NULL, returned_bytes, sizeof(returned_bytes),
                             &returned_length) != 0 ||
        returned_length != sizeof(expected_bytes) ||
        memcmp(returned_bytes, expected_bytes, sizeof(expected_bytes)) != 0) {
        MMLLOG_ERROR(log->logger,
                     "Kernel line-window bytes differ after text/paste/undo/redo (returned=%llu)",
                     (unsigned long long)returned_length);
        goto cleanup;
    }

    if (send_key_and_drain(transport, session, "s", CDIN_FRONTEND_MOD_CTRL, &version) != 0 ||
        !verify_saved_bytes(path, expected_bytes, sizeof(expected_bytes))) {
        MMLLOG_ERROR(log->logger, "Runtime Ctrl+S did not atomically save exact document bytes");
        goto cleanup;
    }

    if (send_command_and_drain(transport, session, "document.close",
                               NULL, NULL, 0u, NULL) != 0) {
        MMLLOG_ERROR(log->logger, "Runtime document.close failed");
        goto cleanup;
    }
    view_id[0] = '\0';
    version = 0u;
    if (send_command_and_drain(transport, session, "document.open",
                               path, view_id, sizeof(view_id), &version) != 0 ||
        view_id[0] == '\0') {
        MMLLOG_ERROR(log->logger, "Runtime document.open did not recreate a view");
        goto cleanup;
    }

    returned_length = 0u;
    memset(returned_bytes, 0, sizeof(returned_bytes));
    if (cdin_frontend_session_request_lines(session, view_id, 0u, 2u, version) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(transport, session, "response",
                             NULL, 0u, NULL, returned_bytes, sizeof(returned_bytes),
                             &returned_length) != 0 ||
        returned_length != sizeof(expected_bytes) ||
        memcmp(returned_bytes, expected_bytes, sizeof(expected_bytes)) != 0) {
        MMLLOG_ERROR(log->logger,
                     "Reopened document bytes differ from the saved Kernel snapshot");
        goto cleanup;
    }

    if (send_command_and_drain(transport, session, "document.close",
                               NULL, NULL, 0u, NULL) != 0) {
        MMLLOG_ERROR(log->logger, "Runtime final document.close failed");
        goto cleanup;
    }
    MMLLOG_INFO(log->logger,
                "Frontend document smoke passed: text/paste, undo/redo, atomic save, close/open and %llu exact bytes",
                (unsigned long long)sizeof(expected_bytes));
    result = 0;

cleanup:
    (void)remove(path);
    return result;
}

static int cdin_frontend_multisession_smoke(cdin_backend *backend, cdin_log *log);

static int cdin_frontend_capability_smoke(
    cdin_inproc_transport *transport,
    cdin_frontend_session *session,
    cdin_log *log)
{
    static const uint8_t cancelled_preedit[] = "temporary-preedit";
    static const uint8_t committed_text[] = {
        0xd8u, 0xb3u, 0xd9u, 0x84u, 0xd8u, 0xa7u, 0xd9u, 0x85u
    }; /* UTF-8: "سلام" */
    char view_id[64];
    uint64_t version = 0u;
    uint64_t layout_revision = 0u;
    uint64_t composition_id = 0u;
    uint64_t after_cancel_version = 0u;
    uint8_t line_bytes[128];
    size_t line_length = 0u;
    cdin_frontend_protocol_status status;

    if (transport == NULL || session == NULL || log == NULL ||
        (cdin_frontend_session_accepted_capabilities(session) &
         (CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_IME_COMPOSITION) |
          CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_PANE_SPLITTER_RESIZE))) !=
         (CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_IME_COMPOSITION) |
          CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_PANE_SPLITTER_RESIZE))) {
        return -1;
    }

    if (send_command_and_drain_layout(
            transport, session, "document.new", NULL,
            view_id, sizeof(view_id), &version, &layout_revision) != 0 ||
        view_id[0] == '\0' || layout_revision == 0u) {
        MMLLOG_ERROR(log->logger, "Capability smoke could not create a Runtime-owned document and capture its layout revision");
        return -1;
    }

    /* A request against an older layout must be rejected before Runtime is
     * asked to mutate the PaneTree, even when the split ID is unknown. */
    status = cdin_frontend_session_send_pane_splitter_resize(
        session, 1u, "split-does-not-exist",
        layout_revision - 1u, 5000u);
    if (status != CDIN_FRONTEND_PROTOCOL_OK ||
        drain_pane_splitter_result(
            transport, session, 1u, "stale_revision", layout_revision) != 0) {
        MMLLOG_ERROR(log->logger, "PaneTree splitter stale-revision guard failed");
        return -1;
    }

    /* The current product Runtime has no user-facing command for creating a
     * split. Exercise the negative path that is available through the public
     * product API: a current-revision request for an unknown split is rejected
     * by Runtime without changing the layout. The positive mutation remains a
     * separate #118 blocker until a public split-creation path exists. */
    status = cdin_frontend_session_send_pane_splitter_resize(
        session, 2u, "split-does-not-exist", layout_revision, 5000u);
    if (status != CDIN_FRONTEND_PROTOCOL_OK ||
        drain_pane_splitter_result(
            transport, session, 2u, "not_found", layout_revision) != 0) {
        MMLLOG_ERROR(log->logger, "PaneTree splitter unknown-node rejection failed");
        return -1;
    }

    composition_id = cdin_frontend_session_next_ime_composition_id(session);
    if (composition_id == 0u ||
        cdin_frontend_session_ime_start(
            session, composition_id, view_id, version) != CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_ime_update(
            session, composition_id, cancelled_preedit,
            sizeof(cancelled_preedit) - 1u,
            sizeof(cancelled_preedit) - 1u, 0u, 0u) != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "IME preedit start/update protocol path failed");
        return -1;
    }

    /* Preedit must remain ephemeral even while composition is active; verify
     * the canonical document bytes before sending cancel. */
    line_length = 0u;
    if (cdin_frontend_session_request_lines(
            session, view_id, 0u, 4u, version) != CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(
            transport, session, "response", NULL, 0u, NULL,
            line_bytes, sizeof(line_bytes), &line_length) != 0 ||
        line_length != 0u) {
        MMLLOG_ERROR(log->logger, "IME preedit mutated the canonical document");
        return -1;
    }

    if (cdin_frontend_session_ime_cancel(
            session, composition_id, "ime_cancelled") != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "IME cancel protocol path failed");
        return -1;
    }

    line_length = 0u;
    if (cdin_frontend_session_request_lines(
            session, view_id, 0u, 4u, version) != CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(
            transport, session, "response", NULL, 0u, NULL,
            line_bytes, sizeof(line_bytes), &line_length) != 0 ||
        line_length != 0u) {
        MMLLOG_ERROR(log->logger, "IME cancel mutated the document or its version");
        return -1;
    }

    composition_id = cdin_frontend_session_next_ime_composition_id(session);
    if (composition_id == 0u ||
        cdin_frontend_session_ime_start(
            session, composition_id, view_id, version) != CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_ime_update(
            session, composition_id, committed_text, sizeof(committed_text),
            sizeof(committed_text), 0u, 0u) != CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_ime_commit(
            session, composition_id, committed_text, sizeof(committed_text)) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(
            transport, session, "snapshot", NULL, 0u,
            &after_cancel_version, NULL, 0u, NULL) != 0 ||
        version == UINT64_MAX || after_cancel_version != version + 1u) {
        MMLLOG_ERROR(log->logger, "IME exact-once commit did not advance the document version exactly once");
        return -1;
    }

    line_length = 0u;
    if (cdin_frontend_session_request_lines(
            session, view_id, 0u, 4u, after_cancel_version) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(
            transport, session, "response", NULL, 0u, NULL,
            line_bytes, sizeof(line_bytes), &line_length) != 0 ||
        line_length != sizeof(committed_text) ||
        memcmp(line_bytes, committed_text, sizeof(committed_text)) != 0) {
        MMLLOG_ERROR(log->logger, "IME commit did not preserve exact UTF-8 document bytes");
        return -1;
    }

    /* Reusing the same composition ID must not apply the committed bytes a
     * second time. The backend rejects a duplicate composition-tagged input. */
    transport->expect_duplicate_ime_commit = 1;
    transport->duplicate_ime_commit_rejected = 0;
    transport->expected_duplicate_composition_id = composition_id;
    transport->duplicate_ime_commit_status = CDIN_BACKEND_OK;
    status = cdin_frontend_session_ime_commit(
        session, composition_id, committed_text, sizeof(committed_text));
    if (status != CDIN_FRONTEND_PROTOCOL_OK ||
        transport->expect_duplicate_ime_commit != 0 ||
        transport->duplicate_ime_commit_rejected == 0 ||
        transport->duplicate_ime_commit_status != CDIN_BACKEND_INVALID_STATE) {
        MMLLOG_ERROR(log->logger,
            "IME duplicate commit was not rejected by Backend: send=%s rejected=%d pending=%d",
            cdin_frontend_protocol_status_name(status),
            transport->duplicate_ime_commit_rejected,
            transport->expect_duplicate_ime_commit);
        return -1;
    }
    MMLLOG_INFO(log->logger, "IME duplicate commit rejected by Backend status=%s",
                cdin_backend_status_name(transport->duplicate_ime_commit_status));

    line_length = 0u;
    {
        cdin_frontend_protocol_status read_status =
            cdin_frontend_session_request_lines(
                session, view_id, 0u, 4u, after_cancel_version);
        int drain_status = read_status == CDIN_FRONTEND_PROTOCOL_OK
            ? drain_frontend_batch(
                transport, session, "response", NULL, 0u, NULL,
                line_bytes, sizeof(line_bytes), &line_length)
            : -1;
        if (read_status != CDIN_FRONTEND_PROTOCOL_OK || drain_status != 0 ||
            line_length != sizeof(committed_text) ||
            memcmp(line_bytes, committed_text, sizeof(committed_text)) != 0) {
            MMLLOG_ERROR(log->logger,
                "IME duplicate commit idempotency read failed read_status=%s drain=%d bytes=%llu expected=%llu actual_prefix=%02x%02x%02x%02x",
                cdin_frontend_protocol_status_name(read_status), drain_status,
                (unsigned long long)line_length,
                (unsigned long long)sizeof(committed_text),
                line_bytes[0], line_bytes[1], line_bytes[2], line_bytes[3]);
            return -1;
        }
    }

    MMLLOG_INFO(log->logger,
                "Frontend capability smoke passed: PaneTree stale/unknown split rejection and IME cancel/exact-once UTF-8 commit");
    return 0;
}

int cdin_frontend_backend_smoke(cdin_backend *backend, cdin_log *log)
{
    cdin_inproc_transport transport;
    cdin_frontend_protocol_io io;
    cdin_frontend_client client;
    cdin_frontend_session session;
    cdin_frontend_protocol_message_view message;
    uint8_t *client_buffer = NULL;
    cdin_backend_status backend_status;
    cdin_frontend_protocol_status protocol_status;
    size_t snapshot_messages;
    size_t index;
    size_t options_count = 0u, styles_count = 0u, layout_count = 0u, flush_count = 0u;
    uint64_t last_wire_sequence = 0u;
    uint64_t snapshot_revision = 0u;
    int result = -1;

    if (backend == NULL || log == NULL || log->logger == NULL) return -1;
    if (cdin_frontend_multisession_smoke(backend, log) != 0) {
        MMLLOG_ERROR(log->logger, "Frontend multi-session lifecycle smoke failed");
        return -1;
    }
    memset(&transport, 0, sizeof(transport));
    transport.backend = backend;
    transport.incoming = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    transport.outgoing = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    client_buffer = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    if (transport.incoming == NULL || transport.outgoing == NULL || client_buffer == NULL) {
        MMLLOG_ERROR(log->logger, "Frontend protocol smoke could not allocate frame buffers");
        goto cleanup;
    }

    backend_status = cdin_backend_frontend_open(backend, &transport.frontend);
    if (backend_status != CDIN_BACKEND_OK) {
        MMLLOG_ERROR(log->logger, "Backend frontend open failed: %s",
                     cdin_backend_status_name(backend_status));
        goto cleanup;
    }

    io.context = &transport;
    io.read = cdin_inproc_read;
    io.write = cdin_inproc_write;
    protocol_status = cdin_frontend_client_init(
        &client, &io, client_buffer, CDIN_SMOKE_FRAME_CAPACITY,
        CDIN_SMOKE_FRAME_BYTES);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Frontend client init failed: %s",
                     cdin_frontend_protocol_status_name(protocol_status));
        goto cleanup;
    }

    cdin_frontend_session_init(&session, &client, NULL, "cdin-headless-smoke");
    protocol_status = cdin_frontend_session_set_capabilities(
        &session,
        CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_DRIVER_ROLE_EVENTS) |
        CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_PANE_SPLITTER_RESIZE) |
        CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_IME_COMPOSITION));
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Frontend capability setup failed: %s",
                     cdin_frontend_protocol_status_name(protocol_status));
        goto cleanup;
    }
    protocol_status = cdin_frontend_session_hello(&session);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Frontend HELLO failed: %s",
                     cdin_frontend_protocol_status_name(protocol_status));
        goto cleanup;
    }
    protocol_status = cdin_frontend_session_receive(&session, &message);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK ||
        message.type != CDIN_FRONTEND_PROTOCOL_HELLO_ACK ||
        session.client_id == 0u || session.session_id == 0u ||
        session.state != CDIN_FRONTEND_SESSION_NEGOTIATED ||
        (cdin_frontend_session_accepted_capabilities(&session) &
         (CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_IME_COMPOSITION) |
          CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_PANE_SPLITTER_RESIZE))) !=
         (CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_IME_COMPOSITION) |
          CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_PANE_SPLITTER_RESIZE))) {
        MMLLOG_ERROR(log->logger, "Frontend HELLO_ACK validation or optional-capability acceptance failed");
        goto cleanup;
    }

    protocol_status = cdin_frontend_session_attach(&session, "cdin-smoke-view", "cells", 80u, 24u);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Frontend ATTACH send failed: %s",
                     cdin_frontend_protocol_status_name(protocol_status));
        goto cleanup;
    }
    snapshot_messages = cdin_backend_frontend_pending(transport.frontend);
    if (snapshot_messages < 2u) {
        MMLLOG_ERROR(log->logger, "Backend did not queue an initial UI snapshot after ATTACH");
        goto cleanup;
    }
    for (index = 0u; index < snapshot_messages; index++) {
        uint64_t sequence;
        protocol_status = cdin_frontend_session_receive(&session, &message);
        if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK ||
            message.sequence <= last_wire_sequence) {
            MMLLOG_ERROR(log->logger, "Frontend snapshot frame/order validation failed");
            goto cleanup;
        }
        last_wire_sequence = message.sequence;
        switch (message.type) {
        case CDIN_FRONTEND_PROTOCOL_UI_OPTIONS: options_count++; break;
        case CDIN_FRONTEND_PROTOCOL_UI_STYLE_TABLE: styles_count++; break;
        case CDIN_FRONTEND_PROTOCOL_UI_LAYOUT: layout_count++; break;
        case CDIN_FRONTEND_PROTOCOL_UI_FLUSH: {
            char scope[16];
            size_t scope_length = 0u;
            if (cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "scope",
                    scope, sizeof(scope), &scope_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                scope_length != 8u || memcmp(scope, "snapshot", 8u) != 0 ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "revision",
                    &snapshot_revision) != CDIN_FRONTEND_PROTOCOL_OK ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "sequence",
                    &sequence) != CDIN_FRONTEND_PROTOCOL_OK ||
                sequence == 0u || sequence != session.last_flush_sequence) {
                MMLLOG_ERROR(log->logger, "Initial UI snapshot flush marker is invalid");
                goto cleanup;
            }
            flush_count++;
            if (index + 1u != snapshot_messages ||
                cdin_backend_frontend_pending(transport.frontend) == 0u) {
                MMLLOG_ERROR(log->logger, "Snapshot flush was not the final queued message");
                goto cleanup;
            }
            protocol_status = cdin_frontend_session_ack(&session, sequence);
            if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
                MMLLOG_ERROR(log->logger, "Initial UI snapshot ACK send failed: %s",
                             cdin_frontend_protocol_status_name(protocol_status));
                goto cleanup;
            }
            break;
        }
        default:
            break;
        }
    }
    if (options_count != 1u || styles_count != 1u || layout_count != 1u ||
        flush_count != 1u ||
        session.state != CDIN_FRONTEND_SESSION_ATTACHED ||
        cdin_backend_frontend_pending(transport.frontend) != 0u) {
        MMLLOG_ERROR(log->logger,
                     "Initial UI snapshot incomplete options=%llu styles=%llu layout=%llu flush=%llu pending=%llu",
                     (unsigned long long)options_count, (unsigned long long)styles_count,
                     (unsigned long long)layout_count, (unsigned long long)flush_count,
                     (unsigned long long)cdin_backend_frontend_pending(transport.frontend));
        goto cleanup;
    }

    protocol_status = cdin_frontend_session_resize(&session, 100u, 30u);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Frontend resize propagation failed: %s",
                     cdin_frontend_protocol_status_name(protocol_status));
        goto cleanup;
    }

    if (cdin_frontend_document_smoke(&transport, &session, log) != 0) {
        MMLLOG_ERROR(log->logger, "Frontend/Runtime/Kernel document workflow smoke failed");
        goto cleanup;
    }
    if (cdin_frontend_file_fixture_smoke(&transport, &session, log) != 0 ||
        cdin_frontend_filesystem_failure_smoke(&transport, &session, log) != 0) {
        MMLLOG_ERROR(log->logger, "Frontend filesystem and byte-fixture smoke failed");
        goto cleanup;
    }

    if (cdin_frontend_capability_smoke(&transport, &session, log) != 0) {
        MMLLOG_ERROR(log->logger, "Frontend IME/PaneTree capability product smoke failed");
        goto cleanup;
    }

    MMLLOG_INFO(log->logger,
                "Frontend attach smoke passed: snapshot revision=%llu messages=%llu ordered flush/ACK and resize",
                (unsigned long long)snapshot_revision,
                (unsigned long long)snapshot_messages);
    result = 0;

cleanup:
    if (transport.frontend != NULL) {
        backend_status = cdin_backend_frontend_close(transport.frontend);
        if (backend_status != CDIN_BACKEND_OK) {
            MMLLOG_ERROR(log->logger, "Backend frontend close failed: %s",
                         cdin_backend_status_name(backend_status));
            result = -1;
        }
    }
    free(client_buffer);
    free(transport.outgoing);
    free(transport.incoming);
    return result;
}



typedef struct cdin_multisession_peer {
    cdin_inproc_transport transport;
    cdin_frontend_protocol_io io;
    cdin_frontend_client client;
    cdin_frontend_session session;
    uint8_t *client_buffer;
} cdin_multisession_peer;

static int cdin_multisession_peer_open(cdin_backend *backend,
                                       cdin_multisession_peer *peer,
                                       const char *name)
{
    cdin_frontend_protocol_message_view message;
    cdin_frontend_protocol_status protocol_status;
    cdin_backend_status backend_status;
    cdin_frontend_capability_mask role_capability =
        CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_DRIVER_ROLE_EVENTS) |
        CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_PANE_SPLITTER_RESIZE) |
        CDIN_FRONTEND_CAP_BIT(CDIN_FRONTEND_CAP_IME_COMPOSITION);

    if (backend == NULL || peer == NULL || name == NULL) return -1;
    memset(peer, 0, sizeof(*peer));
    peer->transport.backend = backend;
    peer->transport.incoming = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    peer->transport.outgoing = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    peer->client_buffer = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    if (peer->transport.incoming == NULL || peer->transport.outgoing == NULL ||
        peer->client_buffer == NULL) return -1;

    backend_status = cdin_backend_frontend_open(backend, &peer->transport.frontend);
    if (backend_status != CDIN_BACKEND_OK) return -1;
    peer->io.context = &peer->transport;
    peer->io.read = cdin_inproc_read;
    peer->io.write = cdin_inproc_write;
    protocol_status = cdin_frontend_client_init(
        &peer->client, &peer->io, peer->client_buffer,
        CDIN_SMOKE_FRAME_CAPACITY, CDIN_SMOKE_FRAME_BYTES);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) return -1;

    cdin_frontend_session_init(&peer->session, &peer->client, NULL, name);
    protocol_status = cdin_frontend_session_set_capabilities(&peer->session, role_capability);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_hello(&peer->session) != CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_receive(&peer->session, &message) != CDIN_FRONTEND_PROTOCOL_OK ||
        message.type != CDIN_FRONTEND_PROTOCOL_HELLO_ACK ||
        peer->session.state != CDIN_FRONTEND_SESSION_NEGOTIATED ||
        peer->session.session_id == 0u ||
        (cdin_frontend_session_accepted_capabilities(&peer->session) & role_capability) != role_capability) {
        return -1;
    }
    return 0;
}

static int cdin_multisession_peer_close(cdin_multisession_peer *peer)
{
    int result = 0;
    if (peer == NULL) return -1;
    if (peer->transport.frontend != NULL) {
        cdin_backend_status status =
            cdin_backend_frontend_close(peer->transport.frontend);
        if (status != CDIN_BACKEND_OK) result = -1;
        peer->transport.frontend = NULL;
    }
    free(peer->client_buffer);
    free(peer->transport.outgoing);
    free(peer->transport.incoming);
    memset(peer, 0, sizeof(*peer));
    return result;
}

static int cdin_multisession_drain(cdin_multisession_peer *peer)
{
    size_t attempt;
    if (peer == NULL || peer->transport.frontend == NULL) return -1;
    for (attempt = 0u; attempt < 256u &&
         cdin_backend_frontend_pending(peer->transport.frontend) != 0u; attempt++) {
        cdin_frontend_protocol_message_view message;
        if (cdin_frontend_session_receive(&peer->session, &message) !=
            CDIN_FRONTEND_PROTOCOL_OK) return -1;
        if (message.type == CDIN_FRONTEND_PROTOCOL_ERROR) return -1;
        if (message.type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
            char scope[16];
            size_t scope_length = 0u;
            uint64_t sequence = 0u;
            if (cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "scope",
                    scope, sizeof(scope), &scope_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                scope_length == 0u ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "sequence", &sequence) !=
                    CDIN_FRONTEND_PROTOCOL_OK ||
                sequence == 0u ||
                cdin_frontend_session_ack(&peer->session, sequence) !=
                    CDIN_FRONTEND_PROTOCOL_OK) return -1;
        }
    }
    return cdin_backend_frontend_pending(peer->transport.frontend) == 0u ? 0 : -1;
}

static int cdin_multisession_peer_attach(cdin_multisession_peer *peer,
                                         const char *view_id,
                                         int expect_role_event,
                                         int expect_driver)
{
    size_t attempt;
    int saw_role_event = 0;
    if (peer == NULL || view_id == NULL ||
        cdin_frontend_session_attach(&peer->session, view_id, "cells", 80u, 24u) !=
            CDIN_FRONTEND_PROTOCOL_OK) return -1;

    for (attempt = 0u; attempt < 256u &&
         peer->session.state != CDIN_FRONTEND_SESSION_ATTACHED; attempt++) {
        cdin_frontend_protocol_message_view message;
        if (cdin_frontend_session_receive(&peer->session, &message) !=
            CDIN_FRONTEND_PROTOCOL_OK) return -1;
        if (message.type == CDIN_FRONTEND_PROTOCOL_DRIVER_ROLE_CHANGED) {
            int driver = 0;
            uint64_t epoch = 0u;
            if (saw_role_event ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "epoch", &epoch) !=
                    CDIN_FRONTEND_PROTOCOL_OK ||
                cdin_frontend_protocol_payload_get_bool(
                    message.payload, message.payload_length, "driver", &driver) !=
                    CDIN_FRONTEND_PROTOCOL_OK ||
                epoch != message.sequence || driver == 0 ||
                peer->session.state != CDIN_FRONTEND_SESSION_ATTACH_SENT ||
                !cdin_frontend_session_is_driver(&peer->session)) return -1;
            saw_role_event = 1;
        } else if (message.type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
            char scope[16];
            size_t scope_length = 0u;
            uint64_t sequence = 0u;
            if (cdin_frontend_protocol_payload_get_text(
                    message.payload, message.payload_length, "scope",
                    scope, sizeof(scope), &scope_length) != CDIN_FRONTEND_PROTOCOL_OK ||
                scope_length != 8u || memcmp(scope, "snapshot", 8u) != 0 ||
                cdin_frontend_protocol_payload_get_uint(
                    message.payload, message.payload_length, "sequence", &sequence) !=
                    CDIN_FRONTEND_PROTOCOL_OK ||
                sequence == 0u ||
                cdin_frontend_session_ack(&peer->session, sequence) !=
                    CDIN_FRONTEND_PROTOCOL_OK) return -1;
        } else if (message.type == CDIN_FRONTEND_PROTOCOL_ERROR) {
            return -1;
        }
    }
    if (peer->session.state != CDIN_FRONTEND_SESSION_ATTACHED ||
        saw_role_event != (expect_role_event != 0) ||
        cdin_frontend_session_is_driver(&peer->session) != (expect_driver != 0) ||
        cdin_backend_frontend_pending(peer->transport.frontend) != 0u) return -1;
    return 0;
}

static int cdin_multisession_peer_expect_role(cdin_multisession_peer *peer,
                                              int expected_driver)
{
    cdin_frontend_protocol_message_view message;
    int driver = 0;
    uint64_t epoch = 0u;
    if (peer == NULL ||
        cdin_frontend_session_receive(&peer->session, &message) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        message.type != CDIN_FRONTEND_PROTOCOL_DRIVER_ROLE_CHANGED ||
        cdin_frontend_protocol_payload_get_uint(
            message.payload, message.payload_length, "epoch", &epoch) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_protocol_payload_get_bool(
            message.payload, message.payload_length, "driver", &driver) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        epoch != message.sequence || driver != (expected_driver != 0) ||
        cdin_frontend_session_is_driver(&peer->session) != (expected_driver != 0)) {
        return -1;
    }
    return 0;
}

static int cdin_multisession_peer_detach(cdin_multisession_peer *peer)
{
    cdin_frontend_protocol_message_view message;
    if (peer == NULL ||
        cdin_frontend_session_detach(&peer->session) != CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_frontend_session_receive(&peer->session, &message) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        message.type != CDIN_FRONTEND_PROTOCOL_DETACH_ACK ||
        peer->session.state != CDIN_FRONTEND_SESSION_DETACHED ||
        peer->session.driver != 0) return -1;
    return 0;
}

/* Implements the accepted multi-Frontend and Driver/Observer contract:
 * https://github.com/cdin-editor/spec/blob/main/docs/architecture/frontend-protocol.md#L86-L87
 * Implements the negotiated role-event sequence/epoch contract:
 * https://github.com/cdin-editor/spec/blob/main/docs/architecture/protocol-wire.md#L107-L109
 *
 * Verify two live public Frontend sessions against one Backend. The second
 * session begins as Observer, receives the promotion event when the Driver
 * detaches, then the original client reacquires the free lease on reattach. */
static int cdin_frontend_multisession_smoke(cdin_backend *backend, cdin_log *log)
{
    cdin_multisession_peer first;
    cdin_multisession_peer second;
    int first_open = 0;
    int second_open = 0;
    int result = -1;
    uint64_t backend_session_id = 0u;
    uint64_t disconnected_client_id = 0u;
    uint64_t recovered_document_version = 0u;
    char recovered_document_path[128];
    char recovered_view_id[64];
    static const uint8_t recovered_bytes[] = "reconnect-content-8427";
    uint8_t recovered_output[64];
    size_t recovered_output_length = 0u;

    memset(&first, 0, sizeof(first));
    memset(&second, 0, sizeof(second));
    if (cdin_multisession_peer_open(backend, &first, "cdin-multisession-driver") != 0) {
        MMLLOG_ERROR(log->logger, "Could not negotiate first multi-session Frontend");
        goto cleanup;
    }
    first_open = 1;
    backend_session_id = first.session.session_id;
    disconnected_client_id = first.session.client_id;
    if (cdin_multisession_peer_open(backend, &second, "cdin-multisession-observer") != 0) {
        MMLLOG_ERROR(log->logger, "Could not negotiate second multi-session Frontend");
        goto cleanup;
    }
    second_open = 1;

    if (!first.session.driver || second.session.driver ||
        cdin_multisession_peer_attach(&first, "cdin-multisession-view-1", 0, 1) != 0 ||
        cdin_multisession_peer_attach(&second, "cdin-multisession-view-2", 0, 0) != 0 ||
        cdin_frontend_session_send_key(&second.session, "left", 0u, "press") !=
            CDIN_FRONTEND_PROTOCOL_INVALID_ARGUMENT ||
        cdin_frontend_session_send_pane_splitter_resize(
            &second.session, 77u, "split-observer-must-not-mutate", 1u, 5000u) ==
            CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Initial Driver/Observer assignment or permission gate failed");
        goto cleanup;
    }

    /* Create real Runtime-owned content before disconnecting the peer. The
     * later reconnect must read the same exact bytes from the same Backend
     * session, not merely reacquire a Driver lease. */
    (void)snprintf(recovered_document_path, sizeof(recovered_document_path),
                   "cdin-reconnect-recovery-%lu.txt", CDIN_SMOKE_PROCESS_ID());
    (void)remove(recovered_document_path);
    recovered_view_id[0] = '\0';
    if (send_command_and_drain(
            &first.transport, &first.session, "document.new",
            recovered_document_path, recovered_view_id,
            sizeof(recovered_view_id), &recovered_document_version) != 0 ||
        recovered_view_id[0] == '\0' ||
        cdin_frontend_session_send_text(
            &first.session, recovered_bytes, sizeof(recovered_bytes) - 1u) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(
            &first.transport, &first.session, "snapshot",
            NULL, 0u, &recovered_document_version, NULL, 0u, NULL) != 0 ||
        /* Runtime document updates are broadcast to every attached view. Keep
         * the Observer's ordered queue/ACK state current before lease changes. */
        cdin_multisession_drain(&second) != 0) {
        MMLLOG_ERROR(log->logger, "Could not create and populate the Backend-owned reconnect fixture");
        goto cleanup;
    }

    if (cdin_multisession_peer_detach(&first) != 0 ||
        cdin_multisession_peer_expect_role(&second, 1) != 0 ||
        cdin_multisession_peer_detach(&second) != 0) {
        MMLLOG_ERROR(log->logger, "Driver detach and Observer promotion failed");
        goto cleanup;
    }

    if (cdin_multisession_peer_attach(&first, "cdin-multisession-view-1", 1, 1) != 0) {
        MMLLOG_ERROR(log->logger, "Detached Frontend did not reacquire the Driver lease before snapshot");
        goto cleanup;
    }
    if (cdin_frontend_session_send_key(&first.session, "left", 0u, "press") !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_multisession_drain(&first) != 0 ||
        cdin_multisession_peer_detach(&first) != 0) {
        MMLLOG_ERROR(log->logger, "Reattached Driver could not process and drain a real input event");
        goto cleanup;
    }

    /* Reconnect coverage: attach both peers again, create a Backend-owned
     * document so the first peer has an unconsumed UI batch, then close that
     * peer without DETACH. The remaining Observer must be promoted; a fresh
     * Protocol client must reconnect to the same Backend session, attach as
     * Observer, and become Driver only after the active lease is released. */
    /* Leave the first peer's ordered ATTACH snapshot (and its initial role
     * event, because its lease was reacquired after detach) unread. This gives
     * the disconnect path real pending Backend output without relying on an
     * editor command whose Runtime publication may complete in a later pump. */
    if (cdin_frontend_session_attach(
            &first.session, "cdin-reconnect-pending-view", "cells", 80u, 24u) !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_backend_frontend_pending(first.transport.frontend) == 0u ||
        cdin_multisession_peer_attach(&second, "cdin-multisession-view-2", 0, 0) != 0 ||
        cdin_backend_frontend_pending(first.transport.frontend) == 0u) {
        MMLLOG_ERROR(log->logger, "Could not queue an unread Backend ATTACH snapshot before peer disconnect");
        goto cleanup;
    }
    disconnected_client_id = first.session.client_id;
    if (cdin_multisession_peer_close(&first) != 0) {
        first_open = 0;
        MMLLOG_ERROR(log->logger, "Abrupt Frontend peer close failed");
        goto cleanup;
    }
    first_open = 0;
    if (cdin_multisession_peer_expect_role(&second, 1) != 0) {
        MMLLOG_ERROR(log->logger, "Backend did not promote the surviving Observer after peer loss");
        goto cleanup;
    }
    if (cdin_multisession_peer_open(backend, &first, "cdin-multisession-reconnected") != 0) {
        MMLLOG_ERROR(log->logger, "Fresh Frontend Protocol client could not reconnect");
        goto cleanup;
    }
    first_open = 1;
    if (first.session.session_id != backend_session_id ||
        first.session.client_id == disconnected_client_id ||
        first.session.driver ||
        cdin_multisession_peer_attach(&first, "cdin-multisession-view-1", 0, 0) != 0) {
        MMLLOG_ERROR(log->logger,
                     "Reconnect did not create a fresh Observer client in the existing Backend session");
        goto cleanup;
    }

    recovered_output_length = 0u;
    memset(recovered_output, 0, sizeof(recovered_output));
    if (cdin_frontend_session_request_lines(
            &first.session, recovered_view_id, 0u, 1u,
            recovered_document_version) != CDIN_FRONTEND_PROTOCOL_OK ||
        drain_frontend_batch(
            &first.transport, &first.session, "response",
            NULL, 0u, NULL, recovered_output, sizeof(recovered_output),
            &recovered_output_length) != 0 ||
        recovered_output_length != sizeof(recovered_bytes) - 1u ||
        memcmp(recovered_output, recovered_bytes, sizeof(recovered_bytes) - 1u) != 0) {
        MMLLOG_ERROR(log->logger,
                     "Backend-owned document content did not survive abrupt peer loss and same-session reconnect");
        goto cleanup;
    }

    if (cdin_multisession_peer_detach(&second) != 0 ||
        cdin_multisession_peer_expect_role(&first, 1) != 0 ||
        cdin_frontend_session_send_key(&first.session, "left", 0u, "press") !=
            CDIN_FRONTEND_PROTOCOL_OK ||
        cdin_multisession_drain(&first) != 0 ||
        cdin_multisession_peer_detach(&first) != 0) {
        MMLLOG_ERROR(log->logger,
                     "Reconnected Observer did not receive the released Driver lease and process input");
        goto cleanup;
    }

    MMLLOG_INFO(log->logger,
                "Frontend multi-session smoke passed: Driver/Observer promotion, detach/reattach, abrupt peer loss with queued UI work, same-session reconnect, lease reacquisition and exact Backend-owned document content recovery");
    result = 0;

cleanup:
    if (second_open && cdin_multisession_peer_close(&second) != 0) result = -1;
    if (first_open && cdin_multisession_peer_close(&first) != 0) result = -1;
    return result;
}


typedef struct cdin_tui_context {
    cdin_backend *backend;
    cdin_inproc_transport transport;
    cdin_frontend_protocol_io io;
    cdin_frontend_client client;
    cdin_frontend_session session;
    cdin_frontend_terminal terminal;
    cdin_frontend_input_parser parser;
    cdin_frontend_tui_model *model;
    cdin_log *log;
#ifdef _WIN32
    HANDLE wake_event;
    HANDLE resize_timer;
    int control_handler_installed;
    DWORD terminal_input_mode;
    int terminal_input_mode_valid;
    volatile LONG backend_log_trace_count;
#else
    int wake_read;
    int wake_write;
    int signals_installed;
    struct sigaction previous_winch;
    struct sigaction previous_term;
    struct sigaction previous_int;
#endif
    int terminal_opened;
    int session_initialized;
    int shutdown_called;
    volatile long backend_ready;
    volatile long terminate_pending;
    int flush_escape;
    int parser_ready_pending;
    int terminal_buffer_only;
    int defer_line_requests;
    uint32_t columns;
    uint32_t rows;
    char scratch_path[160];
    char title[192];
    char help_status[192];
    uint8_t *client_buffer;
} cdin_tui_context;

#ifdef _WIN32
static void cdin_tui_trace_console_state(
    cdin_tui_context *context, const char *stage)
{
    HANDLE input;
    HANDLE output;
    HANDLE error;
    HANDLE crt_error;
    DWORD input_mode = 0u;
    DWORD output_mode = 0u;
    DWORD error_mode = 0u;
    DWORD crt_error_mode = 0u;
    DWORD pending = 0u;
    BOOL input_mode_ok;
    BOOL output_mode_ok;
    BOOL error_mode_ok;
    BOOL crt_error_mode_ok;
    BOOL pending_ok;
    if (context == NULL || context->log == NULL || context->log->logger == NULL) return;
    input = GetStdHandle(STD_INPUT_HANDLE);
    output = GetStdHandle(STD_OUTPUT_HANDLE);
    error = GetStdHandle(STD_ERROR_HANDLE);
    crt_error = (HANDLE)_get_osfhandle(_fileno(stderr));
    input_mode_ok = GetConsoleMode(input, &input_mode);
    output_mode_ok = GetConsoleMode(output, &output_mode);
    error_mode_ok = GetConsoleMode(error, &error_mode);
    crt_error_mode_ok = GetConsoleMode(crt_error, &crt_error_mode);
    pending_ok = GetNumberOfConsoleInputEvents(input, &pending);
    MMLLOG_INFO(context->log->logger,
        "Windows TUI console state: stage=%s stdin=%p type=%lu mode_ok=%d mode=0x%08lx stdout=%p type=%lu mode_ok=%d mode=0x%08lx stderr=%p type=%lu mode_ok=%d mode=0x%08lx crt_stderr=%p type=%lu mode_ok=%d mode=0x%08lx pending_ok=%d pending=%lu",
        stage,
        (void *)input, (unsigned long)GetFileType(input), (int)input_mode_ok,
        (unsigned long)input_mode,
        (void *)output, (unsigned long)GetFileType(output), (int)output_mode_ok,
        (unsigned long)output_mode,
        (void *)error, (unsigned long)GetFileType(error), (int)error_mode_ok,
        (unsigned long)error_mode,
        (void *)crt_error, (unsigned long)GetFileType(crt_error), (int)crt_error_mode_ok,
        (unsigned long)crt_error_mode,
        (int)pending_ok, (unsigned long)pending);
}

static int cdin_tui_ensure_raw_input_mode(cdin_tui_context *context, const char *stage)
{
    HANDLE input;
    DWORD current_mode = 0u;
    DWORD error_code;
    if (context == NULL || !context->terminal_input_mode_valid) return -1;
    input = GetStdHandle(STD_INPUT_HANDLE);
    if (input == NULL || input == INVALID_HANDLE_VALUE ||
        !GetConsoleMode(input, &current_mode)) {
        error_code = GetLastError();
        MMLLOG_ERROR(context->log->logger,
                     "Could not inspect Windows TUI input mode at stage=%s: win32_error=%lu",
                     stage != NULL ? stage : "unknown", (unsigned long)error_code);
        return -1;
    }
    if (current_mode == context->terminal_input_mode) return 0;
    if (!SetConsoleMode(input, context->terminal_input_mode)) {
        error_code = GetLastError();
        MMLLOG_ERROR(context->log->logger,
                     "Could not restore Windows TUI raw input mode at stage=%s current=0x%08lx expected=0x%08lx win32_error=%lu",
                     stage != NULL ? stage : "unknown", (unsigned long)current_mode,
                     (unsigned long)context->terminal_input_mode, (unsigned long)error_code);
        return -1;
    }
    MMLLOG_WARN(context->log->logger,
                "Windows TUI input mode changed outside the terminal adapter; raw mode restored stage=%s current=0x%08lx expected=0x%08lx",
                stage != NULL ? stage : "unknown", (unsigned long)current_mode,
                (unsigned long)context->terminal_input_mode);
    return 0;
}
#endif

#ifdef _WIN32
static const char *cdin_tui_backend_log_tag(const char *message)
{
    if (message == NULL) return "empty";
    if (strstr(message, "kernel initialized") != NULL) return "kernel-init";
    if (strstr(message, "logger options configured") != NULL) return "logger-config";
    if (strstr(message, "connected abi=") != NULL) return "kernel-connected";
    if (strstr(message, "instance created") != NULL) return "backend-created";
    if (strstr(message, "startup requested") != NULL) return "start-requested";
    if (strstr(message, "session metadata allocated") != NULL) return "session-created";
    if (strstr(message, "worker pool ready") != NULL) return "worker-pool-created";
    if (strstr(message, "extension resolver enabled") != NULL) return "resolver-init";
    if (strstr(message, "runtime started") != NULL) return "runtime-started";
    if (strstr(message, "Lua state created") != NULL) return "lua-host-ready";
    if (strstr(message, "Runtime Host started") != NULL) return "runtime-host-ready";
    if (strstr(message, "in-process frontend protocol ready") != NULL) return "protocol-ready";
    if (strstr(message, "instance started") != NULL) return "backend-started";
    return "other";
}
#endif

/* Backend logs pass through this callback during startup. Compare the console
 * input mode on both sides of the actual application logger callback so a
 * logger-side console mutation cannot be confused with a Backend stage. */
static void cdin_tui_backend_log_sink(void *opaque, int level,
                                      const char *message, size_t length)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
#ifdef _WIN32
    LONG sequence;
    HANDLE input;
    DWORD mode_before = 0u;
    DWORD mode_after = 0u;
    BOOL mode_before_ok;
    BOOL mode_after_ok;
#endif
    if (context == NULL || context->log == NULL || context->log->logger == NULL) return;
#ifdef _WIN32
    sequence = InterlockedIncrement(&context->backend_log_trace_count);
    input = GetStdHandle(STD_INPUT_HANDLE);
    mode_before_ok = GetConsoleMode(input, &mode_before);
#endif
    cdin_log_backend_sink(context->log, level, message, length);
#ifdef _WIN32
    if (sequence <= 96L) {
        mode_after_ok = GetConsoleMode(input, &mode_after);
        MMLLOG_INFO(context->log->logger,
            "ConPTY Backend log callback: index=%ld tag=%s level=%d bytes=%lu input=%p before_ok=%d before=0x%08lx after_ok=%d after=0x%08lx",
            (long)sequence, cdin_tui_backend_log_tag(message), level,
            (unsigned long)length, (void *)input, (int)mode_before_ok,
            (unsigned long)mode_before, (int)mode_after_ok,
            (unsigned long)mode_after);
    }
#endif
}

/* The Backend wakeup callback may run on a worker thread on Windows.
 * Keep every access to these shared flags atomic on that platform. On POSIX,
 * Backend wakeups are serialized through the nonblocking self-pipe; the flags
 * are only consumed/updated by the owner thread after draining that pipe. */
static void cdin_tui_backend_ready_set(cdin_tui_context *context)
{
    if (context == NULL) return;
#ifdef _WIN32
    (void)InterlockedExchange((volatile LONG *)&context->backend_ready, 1L);
#else
    context->backend_ready = 1L;
#endif
}

static int cdin_tui_backend_ready_take(cdin_tui_context *context)
{
    if (context == NULL) return 0;
#ifdef _WIN32
    return InterlockedExchange((volatile LONG *)&context->backend_ready, 0L) != 0L;
#else
    if (context->backend_ready == 0L) return 0;
    context->backend_ready = 0L;
    return 1;
#endif
}

static void cdin_tui_request_termination(cdin_tui_context *context)
{
    if (context == NULL) return;
#ifdef _WIN32
    (void)InterlockedExchange((volatile LONG *)&context->terminate_pending, 1L);
#else
    context->terminate_pending = 1L;
#endif
}

static int cdin_tui_termination_requested(cdin_tui_context *context)
{
    if (context == NULL) return 0;
#ifdef _WIN32
    return InterlockedCompareExchange(
        (volatile LONG *)&context->terminate_pending, 0L, 0L) != 0L;
#else
    return context->terminate_pending != 0L;
#endif
}

#ifdef _WIN32
static cdin_tui_context *cdin_tui_active_context;
static SRWLOCK cdin_tui_control_lock = SRWLOCK_INIT;

static BOOL WINAPI cdin_tui_console_handler(DWORD control_type)
{
    cdin_tui_context *context;
    BOOL handled = FALSE;
    AcquireSRWLockShared(&cdin_tui_control_lock);
    context = cdin_tui_active_context;
    switch (control_type) {
        case CTRL_C_EVENT:
        case CTRL_BREAK_EVENT:
        case CTRL_CLOSE_EVENT:
        case CTRL_LOGOFF_EVENT:
        case CTRL_SHUTDOWN_EVENT:
            if (context != NULL && context->wake_event != NULL) {
                cdin_tui_request_termination(context);
                (void)SetEvent(context->wake_event);
                handled = TRUE;
            }
            break;
        default:
            break;
    }
    ReleaseSRWLockShared(&cdin_tui_control_lock);
    return handled;
}

static int cdin_tui_create_wakeup_source(cdin_tui_context *context)
{
    LARGE_INTEGER due;
    if (context == NULL) return -1;
    context->wake_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    context->resize_timer = CreateWaitableTimerW(NULL, FALSE, NULL);
    if (context->wake_event == NULL || context->resize_timer == NULL) return -1;
    due.QuadPart = -2500000LL; /* 250 ms, in 100 ns units. */
    if (!SetWaitableTimer(context->resize_timer, &due, 250,
                          NULL, NULL, FALSE)) return -1;
    return 0;
}

static int cdin_tui_install_termination_handler(cdin_tui_context *context)
{
    if (context == NULL || context->wake_event == NULL) return -1;
    AcquireSRWLockExclusive(&cdin_tui_control_lock);
    cdin_tui_active_context = context;
    ReleaseSRWLockExclusive(&cdin_tui_control_lock);
    if (!SetConsoleCtrlHandler(cdin_tui_console_handler, TRUE)) {
        AcquireSRWLockExclusive(&cdin_tui_control_lock);
        cdin_tui_active_context = NULL;
        ReleaseSRWLockExclusive(&cdin_tui_control_lock);
        return -1;
    }
    context->control_handler_installed = 1;
    return 0;
}

static void cdin_tui_restore_termination_handler(cdin_tui_context *context)
{
    if (context == NULL || !context->control_handler_installed) return;
    (void)SetConsoleCtrlHandler(cdin_tui_console_handler, FALSE);
    /* Wait for any already-entered console callback before its event handle
     * can be closed. A callback arriving after unregister sees a NULL owner. */
    AcquireSRWLockExclusive(&cdin_tui_control_lock);
    if (cdin_tui_active_context == context) cdin_tui_active_context = NULL;
    ReleaseSRWLockExclusive(&cdin_tui_control_lock);
    context->control_handler_installed = 0;
}

static void cdin_tui_destroy_wakeup_source(cdin_tui_context *context)
{
    if (context == NULL) return;
    if (context->resize_timer != NULL) {
        (void)CancelWaitableTimer(context->resize_timer);
        (void)CloseHandle(context->resize_timer);
        context->resize_timer = NULL;
    }
    if (context->wake_event != NULL) {
        (void)CloseHandle(context->wake_event);
        context->wake_event = NULL;
    }
}

static int cdin_tui_wait(void *opaque, uint32_t requested_events,
                         int timeout_ms, uint32_t *out_ready_events)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    HANDLE handles[3];
    ULONGLONG deadline = 0u;
    uint32_t ready = 0u;
    DWORD base_timeout = INFINITE;
    HANDLE input;
    static unsigned int conpty_wait_trace_count = 0u;
    static int conpty_wait_armed_trace_written = 0;
    int backend_was_ready;
    int parser_was_ready;
    if (context == NULL || out_ready_events == NULL ||
        (requested_events & CDIN_FRONTEND_TUI_EVENT_ALL) != CDIN_FRONTEND_TUI_EVENT_ALL ||
        context->wake_event == NULL || context->resize_timer == NULL) return -1;
    backend_was_ready = cdin_tui_backend_ready_take(context);
    if (backend_was_ready)
        ready |= CDIN_FRONTEND_TUI_EVENT_BACKEND_READABLE;
    parser_was_ready = context->parser_ready_pending;
    if (parser_was_ready) {
        context->parser_ready_pending = 0;
        context->terminal_buffer_only = 1;
        ready |= CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
    }
    if (cdin_tui_termination_requested(context)) ready |= CDIN_FRONTEND_TUI_EVENT_TERMINATE;
#ifdef _WIN32
    if (cdin_tui_ensure_raw_input_mode(context, "before-wait") != 0) return -1;
#endif
    if (ready != 0u) {
#ifdef _WIN32
        static unsigned int conpty_immediate_ready_trace_count = 0u;
        if (conpty_immediate_ready_trace_count < 32u) {
            HANDLE trace_input = GetStdHandle(STD_INPUT_HANDLE);
            DWORD trace_mode = 0u;
            DWORD trace_pending = 0u;
            BOOL trace_mode_ok = GetConsoleMode(trace_input, &trace_mode);
            BOOL trace_pending_ok = GetNumberOfConsoleInputEvents(
                trace_input, &trace_pending);
            MMLLOG_INFO(context->log->logger,
                "ConPTY wait immediate readiness: ready=0x%08lx backend=%d parser=%d buffer_only=%d parser_length=%lu input=%p mode_ok=%d mode=0x%08lx pending_ok=%d pending=%lu",
                (unsigned long)ready, backend_was_ready, parser_was_ready,
                context->terminal_buffer_only, (unsigned long)context->parser.length,
                (void *)trace_input, (int)trace_mode_ok, (unsigned long)trace_mode,
                (int)trace_pending_ok, (unsigned long)trace_pending);
            conpty_immediate_ready_trace_count++;
        }
#endif
        *out_ready_events = ready;
        return 0;
    }

    /* The terminal adapter switches STD_INPUT_HANDLE to its owned CONIN$
     * handle for both native consoles and ConPTY. Console input handles are
     * waitable, unlike the redirected stdio pipes used by the ConPTY host. */
    input = GetStdHandle(STD_INPUT_HANDLE);
    if (input == NULL || input == INVALID_HANDLE_VALUE) {
        MMLLOG_ERROR(context->log->logger,
                     "TUI standard input handle is invalid: win32_error=%lu",
                     (unsigned long)GetLastError());
        return -1;
    }
    handles[0] = input;
    handles[1] = context->wake_event;
    handles[2] = context->resize_timer;

#ifdef _WIN32
    if (!conpty_wait_armed_trace_written) {
        DWORD mode = 0u;
        DWORD pending = 0u;
        BOOL mode_ok = GetConsoleMode(input, &mode);
        DWORD mode_error = mode_ok ? ERROR_SUCCESS : GetLastError();
        BOOL pending_ok = GetNumberOfConsoleInputEvents(input, &pending);
        DWORD pending_error = pending_ok ? ERROR_SUCCESS : GetLastError();
        DWORD input_type = GetFileType(input);
        MMLLOG_INFO(context->log->logger,
            "ConPTY wait armed: input=%p type=%lu mode_ok=%d mode=0x%08lx mode_error=%lu pending_ok=%d pending=%lu pending_error=%lu",
            (void *)input, (unsigned long)input_type, (int)mode_ok,
            (unsigned long)mode, (unsigned long)mode_error, (int)pending_ok,
            (unsigned long)pending, (unsigned long)pending_error);
        conpty_wait_armed_trace_written = 1;
    }
#endif

    if (timeout_ms >= 0) {
        deadline = GetTickCount64() + (ULONGLONG)timeout_ms;
        base_timeout = (DWORD)timeout_ms;
    }

    for (;;) {
        DWORD timeout = base_timeout;
        DWORD wait_status;
        if (context->parser.length == 1u && context->parser.bytes[0] == 0x1bu &&
            (timeout == INFINITE || timeout > 30u)) timeout = 30u;
        wait_status = WaitForMultipleObjects(3u, handles, FALSE, timeout);
#ifdef _WIN32
        if (conpty_wait_trace_count < 24u) {
            DWORD mode = 0u;
            DWORD pending = 0u;
            BOOL mode_ok = GetConsoleMode(input, &mode);
            BOOL pending_ok = GetNumberOfConsoleInputEvents(input, &pending);
            DWORD wait_error = wait_status == WAIT_FAILED ? GetLastError() : ERROR_SUCCESS;
            MMLLOG_INFO(context->log->logger,
                "ConPTY wait result: status=0x%08lx timeout_ms=%lu wait_error=%lu mode_ok=%d mode=0x%08lx pending_ok=%d pending=%lu",
                (unsigned long)wait_status, (unsigned long)timeout,
                (unsigned long)wait_error, (int)mode_ok, (unsigned long)mode,
                (int)pending_ok, (unsigned long)pending);
            conpty_wait_trace_count++;
        }
#endif
        if (wait_status == WAIT_OBJECT_0) {
#ifdef _WIN32
            MMLLOG_INFO(context->log->logger,
                "ConPTY wait dispatch: source=terminal input=%p",
                (void *)input);
#endif
            *out_ready_events = CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
            return 0;
        }
        if (wait_status == WAIT_OBJECT_0 + 1u) {
            uint32_t wake_ready = 0u;
            if (!ResetEvent(context->wake_event)) {
                MMLLOG_ERROR(context->log->logger,
                             "TUI wake event reset failed: win32_error=%lu",
                             (unsigned long)GetLastError());
                return -1;
            }
            if (cdin_tui_backend_ready_take(context))
                wake_ready |= CDIN_FRONTEND_TUI_EVENT_BACKEND_READABLE;
            if (cdin_tui_termination_requested(context))
                wake_ready |= CDIN_FRONTEND_TUI_EVENT_TERMINATE;
            if (wake_ready != 0u) {
                *out_ready_events = wake_ready;
                return 0;
            }
            /* A coalesced/spurious wake with no pending source is not a
             * readiness event. Keep waiting rather than returning ready=0. */
            continue;
        }
        if (wait_status == WAIT_OBJECT_0 + 2u) {
            uint32_t columns = 0u;
            uint32_t rows = 0u;
            if (context->terminal.size(context->terminal.context, &columns, &rows) != 0) {
                MMLLOG_ERROR(context->log->logger,
                             "TUI terminal size query failed in wait loop: win32_error=%lu",
                             (unsigned long)GetLastError());
                return -1;
            }
            if (columns != context->columns || rows != context->rows) {
                *out_ready_events = CDIN_FRONTEND_TUI_EVENT_RESIZE;
                return 0;
            }
            if (context->parser.length == 1u && context->parser.bytes[0] == 0x1bu) {
                context->flush_escape = 1;
                *out_ready_events = CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
                return 0;
            }
            if (timeout_ms >= 0 && GetTickCount64() >= deadline) {
                MMLLOG_ERROR(context->log->logger,
                             "TUI wait deadline expired without a readiness event");
                return -1;
            }
            /* Routine resize polling found no change; continue blocking. */
            continue;
        }
        if (wait_status == WAIT_TIMEOUT) {
            if (context->parser.length == 1u && context->parser.bytes[0] == 0x1bu) {
                context->flush_escape = 1;
                *out_ready_events = CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
                return 0;
            }
            if (timeout_ms >= 0 && GetTickCount64() >= deadline) {
                MMLLOG_ERROR(context->log->logger,
                             "TUI wait deadline expired without a readiness event");
                return -1;
            }
            continue;
        }
        MMLLOG_ERROR(context->log->logger,
                     "TUI wait failed: win32_error=%lu",
                     (unsigned long)GetLastError());
        return -1;
    }
}

static void cdin_tui_backend_wakeup(void *opaque)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    if (context == NULL || context->wake_event == NULL) return;
    cdin_tui_backend_ready_set(context);
    (void)SetEvent(context->wake_event);
}

#else
static volatile sig_atomic_t cdin_tui_signal_write_fd = -1;

static void cdin_tui_signal_handler(int signal_number)
{
    int descriptor = (int)cdin_tui_signal_write_fd;
    uint8_t code = signal_number == SIGWINCH ? (uint8_t)'R' : (uint8_t)'T';
    if (descriptor >= 0) {
        ssize_t written = write(descriptor, &code, 1u);
        (void)written;
    }
}

static int cdin_tui_set_nonblocking(int descriptor)
{
    int flags = fcntl(descriptor, F_GETFL, 0);
    int descriptor_flags;
    if (flags < 0 || fcntl(descriptor, F_SETFL, flags | O_NONBLOCK) != 0) return -1;
    descriptor_flags = fcntl(descriptor, F_GETFD, 0);
    if (descriptor_flags < 0 ||
        fcntl(descriptor, F_SETFD, descriptor_flags | FD_CLOEXEC) != 0) return -1;
    return 0;
}

static int cdin_tui_create_wakeup_source(cdin_tui_context *context)
{
    int descriptors[2];
    if (context == NULL || pipe(descriptors) != 0) return -1;
    if (cdin_tui_set_nonblocking(descriptors[0]) != 0 ||
        cdin_tui_set_nonblocking(descriptors[1]) != 0) {
        (void)close(descriptors[0]);
        (void)close(descriptors[1]);
        return -1;
    }
    context->wake_read = descriptors[0];
    context->wake_write = descriptors[1];
    return 0;
}

static void cdin_tui_signal_write(cdin_tui_context *context, uint8_t code)
{
    ssize_t result;
    if (context == NULL || context->wake_write < 0) return;
    do {
        result = write(context->wake_write, &code, 1u);
    } while (result < 0 && errno == EINTR);
}

static int cdin_tui_install_termination_handler(cdin_tui_context *context)
{
    struct sigaction action;
    if (context == NULL || context->wake_write < 0) return -1;
    memset(&action, 0, sizeof(action));
    action.sa_handler = cdin_tui_signal_handler;
    if (sigemptyset(&action.sa_mask) != 0) return -1;
    cdin_tui_signal_write_fd = (sig_atomic_t)context->wake_write;
    if (sigaction(SIGWINCH, &action, &context->previous_winch) != 0) goto fail;
    if (sigaction(SIGTERM, &action, &context->previous_term) != 0) {
        (void)sigaction(SIGWINCH, &context->previous_winch, NULL);
        goto fail;
    }
    if (sigaction(SIGINT, &action, &context->previous_int) != 0) {
        (void)sigaction(SIGTERM, &context->previous_term, NULL);
        (void)sigaction(SIGWINCH, &context->previous_winch, NULL);
        goto fail;
    }
    context->signals_installed = 1;
    return 0;
fail:
    cdin_tui_signal_write_fd = -1;
    return -1;
}

static void cdin_tui_restore_termination_handler(cdin_tui_context *context)
{
    if (context == NULL || !context->signals_installed) return;
    cdin_tui_signal_write_fd = -1;
    (void)sigaction(SIGINT, &context->previous_int, NULL);
    (void)sigaction(SIGTERM, &context->previous_term, NULL);
    (void)sigaction(SIGWINCH, &context->previous_winch, NULL);
    context->signals_installed = 0;
}

static void cdin_tui_destroy_wakeup_source(cdin_tui_context *context)
{
    if (context == NULL) return;
    if (context->wake_read >= 0) {
        (void)close(context->wake_read);
        context->wake_read = -1;
    }
    if (context->wake_write >= 0) {
        (void)close(context->wake_write);
        context->wake_write = -1;
    }
}

static void cdin_tui_backend_wakeup(void *opaque)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    if (context != NULL && context->wake_write >= 0)
        cdin_tui_signal_write(context, (uint8_t)'B');
}

static int cdin_tui_wait(void *opaque, uint32_t requested_events,
                         int timeout_ms, uint32_t *out_ready_events)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    struct pollfd descriptors[2];
    int timeout = timeout_ms;
    int polled;
    uint32_t ready = 0u;
    if (context == NULL || out_ready_events == NULL ||
        (requested_events & CDIN_FRONTEND_TUI_EVENT_ALL) != CDIN_FRONTEND_TUI_EVENT_ALL) {
        return -1;
    }
    if (cdin_tui_backend_ready_take(context))
        ready |= CDIN_FRONTEND_TUI_EVENT_BACKEND_READABLE;
    if (context->parser_ready_pending) {
        context->parser_ready_pending = 0;
        context->terminal_buffer_only = 1;
        ready |= CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
    }
    if (cdin_tui_termination_requested(context)) {
        *out_ready_events = ready | CDIN_FRONTEND_TUI_EVENT_TERMINATE;
        return 0;
    }
    if (ready != 0u) {
        *out_ready_events = ready;
        return 0;
    }
    if (context->parser.length == 1u && context->parser.bytes[0] == 0x1bu) timeout = 30;
    descriptors[0].fd = STDIN_FILENO;
    descriptors[0].events = POLLIN;
    descriptors[0].revents = 0;
    descriptors[1].fd = context->wake_read;
    descriptors[1].events = POLLIN;
    descriptors[1].revents = 0;
    do {
        polled = poll(descriptors, (nfds_t)2u, timeout);
    } while (polled < 0 && errno == EINTR);
    if (polled < 0) return -1;
    if (polled == 0) {
        if (context->parser.length == 1u && context->parser.bytes[0] == 0x1bu) {
            context->flush_escape = 1;
            *out_ready_events = CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
        } else *out_ready_events = 0u;
        return 0;
    }
    if ((descriptors[0].revents & (POLLIN | POLLHUP)) != 0)
        ready |= CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE;
    if ((descriptors[0].revents & (POLLERR | POLLNVAL)) != 0) return -1;
    if ((descriptors[1].revents & POLLIN) != 0) {
        uint8_t bytes[128];
        ssize_t amount;
        for (;;) {
            amount = read(context->wake_read, bytes, sizeof(bytes));
            if (amount > 0) {
                ssize_t index;
                for (index = 0; index < amount; index++) {
                    switch (bytes[index]) {
                        case 'B': ready |= CDIN_FRONTEND_TUI_EVENT_BACKEND_READABLE; break;
                        case 'R': ready |= CDIN_FRONTEND_TUI_EVENT_RESIZE; break;
                        case 'T':
                            cdin_tui_request_termination(context);
                            ready |= CDIN_FRONTEND_TUI_EVENT_TERMINATE;
                            break;
                        default: break;
                    }
                }
                continue;
            }
            if (amount < 0 && errno == EINTR) continue;
            if (amount < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
            if (amount == 0) break;
            return -1;
        }
    }
    if ((descriptors[1].revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) return -1;
    *out_ready_events = ready;
    return ready != 0u ? 0 : -1;
}
#endif

static int cdin_tui_dispatch_input(cdin_tui_context *context,
                                   const cdin_frontend_input_event *event)
{
    cdin_frontend_protocol_status status;
    if (context == NULL || event == NULL) return -1;
#ifdef _WIN32
    if (event->kind == CDIN_FRONTEND_INPUT_KEY &&
        (event->modifiers & CDIN_FRONTEND_MOD_CTRL) != 0u &&
        (strcmp(event->key, "s") == 0 || strcmp(event->key, "q") == 0)) {
        MMLLOG_INFO(context->log->logger,
            "ConPTY control key decoded: key=%s modifiers=0x%08lx",
            event->key, (unsigned long)event->modifiers);
    }
#endif
    if (event->kind == CDIN_FRONTEND_INPUT_KEY &&
        (event->modifiers & CDIN_FRONTEND_MOD_CTRL) != 0u &&
        (strcmp(event->key, "c") == 0 || strcmp(event->key, "q") == 0)) {
        cdin_tui_request_termination(context);
        return 0;
    }
    status = cdin_frontend_tui_send_input(&context->session, event);
#ifdef _WIN32
    if (event->kind == CDIN_FRONTEND_INPUT_KEY &&
        (event->modifiers & CDIN_FRONTEND_MOD_CTRL) != 0u &&
        strcmp(event->key, "s") == 0) {
        MMLLOG_INFO(context->log->logger,
            "ConPTY Ctrl+S Protocol send result: %s",
            cdin_frontend_protocol_status_name(status));
    }
#endif
    if (status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(context->log->logger, "TUI input forwarding failed: %s",
                     cdin_frontend_protocol_status_name(status));
        return -1;
    }
    /* The in-process transport pumps synchronously; still schedule a Backend
     * drain so the common event loop applies and renders every resulting batch. */
    cdin_tui_backend_ready_set(context);
    return 0;
}

static int cdin_tui_parse_pending(cdin_tui_context *context, size_t budget,
                                  size_t *out_processed)
{
    size_t processed = 0u;
    while (processed < budget) {
        cdin_frontend_input_event event;
        int flush_escape = context->flush_escape;
        cdin_frontend_input_parser_status status;
        context->flush_escape = 0;
        status = cdin_frontend_input_parser_next(&context->parser, flush_escape, &event);
        if (status == CDIN_FRONTEND_INPUT_PARSER_EVENT) {
            if (cdin_tui_dispatch_input(context, &event) != 0) return -1;
            processed++;
            continue;
        }
        if (status == CDIN_FRONTEND_INPUT_PARSER_INVALID) continue;
        if (status == CDIN_FRONTEND_INPUT_PARSER_LIMIT_EXCEEDED) {
            MMLLOG_WARN(context->log->logger, "TUI discarded an oversized bracketed paste");
            continue;
        }
        if (status == CDIN_FRONTEND_INPUT_PARSER_NEED_MORE) break;
        return -1;
    }
    *out_processed = processed;
    return 0;
}

#ifdef _WIN32
static void cdin_tui_log_control_input(
    cdin_tui_context *context, const uint8_t *bytes, size_t length)
{
    size_t index = 0u;
    if (context == NULL || (bytes == NULL && length != 0u)) return;
    while (index < length) {
        size_t end;
        size_t cursor;
        char encoded[128];
        size_t used = 0u;
        if (bytes[index] == 0x1bu) {
            end = index + 1u;
            if (end < length && (bytes[end] == '[' || bytes[end] == 'O')) {
                end++;
                while (end < length && end - index <= 32u &&
                       !(bytes[end] >= 0x40u && bytes[end] <= 0x7eu)) {
                    end++;
                }
                if (end < length && end - index <= 32u) end++;
            } else if (end < length) {
                end++;
            }
        } else if (bytes[index] < 0x20u || bytes[index] == 0x7fu) {
            end = index + 1u;
        } else {
            index++;
            continue;
        }

        for (cursor = index; cursor < end && used + 4u < sizeof(encoded); cursor++) {
            int written = snprintf(encoded + used, sizeof(encoded) - used,
                                   "%s%02x", used == 0u ? "" : " ",
                                   (unsigned int)bytes[cursor]);
            if (written < 0 || (size_t)written >= sizeof(encoded) - used) break;
            used += (size_t)written;
        }
        encoded[used] = '\0';
        MMLLOG_INFO(context->log->logger,
                    "ConPTY input control sequence bytes=%s",
                    encoded[0] != '\0' ? encoded : "(truncated)");
        index = end > index ? end : index + 1u;
    }
}
#endif

static cdin_frontend_tui_io_result cdin_tui_drain_terminal(
    void *opaque, size_t max_items, size_t *out_processed)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    uint8_t bytes[4096];
    ptrdiff_t amount;
    size_t processed = 0u;
    int was_escape_timeout;
    int buffer_only;
#ifdef _WIN32
    int conpty_trace_this_drain;
    static unsigned int conpty_drain_trace_count = 0u;
#endif
    if (context == NULL || out_processed == NULL || max_items == 0u) {
        return CDIN_FRONTEND_TUI_IO_FAILURE;
    }
    *out_processed = 0u;
    was_escape_timeout = context->flush_escape;
    buffer_only = context->terminal_buffer_only;
#ifdef _WIN32
    conpty_trace_this_drain = conpty_drain_trace_count < 64u;
    if (conpty_trace_this_drain) conpty_drain_trace_count++;
    if (conpty_trace_this_drain) {
        MMLLOG_INFO(context->log->logger,
            "ConPTY terminal drain enter: max_items=%lu parser_length=%lu parser_ready=%d buffer_only=%d flush_escape=%d",
            (unsigned long)max_items, (unsigned long)context->parser.length,
            context->parser_ready_pending, buffer_only, was_escape_timeout);
    }
#endif
    context->terminal_buffer_only = 0;
    if (cdin_tui_parse_pending(context, max_items, &processed) != 0) {
        MMLLOG_ERROR(context->log->logger, "TUI input parser failed before terminal read");
        return CDIN_FRONTEND_TUI_IO_FAILURE;
    }
#ifdef _WIN32
    if (conpty_trace_this_drain) {
        MMLLOG_INFO(context->log->logger,
            "ConPTY terminal drain parsed: processed=%lu parser_length=%lu",
            (unsigned long)processed, (unsigned long)context->parser.length);
    }
#endif
    if (processed != 0u) {
        if (processed == max_items && context->parser.length != 0u) {
            context->parser_ready_pending = 1;
        }
#ifdef _WIN32
        /* Windows console ReadFile is blocking. A terminal readiness turn
         * permits one OS read only; later drain iterations must consume
         * parser-buffered events and return AGAIN so Backend wakeups can run. */
        context->terminal_buffer_only = 1;
#endif
        *out_processed = processed;
        return CDIN_FRONTEND_TUI_IO_PROGRESS;
    }
    /* Parser-buffer and ESC-timeout notifications do not authorize a read
     * from the blocking terminal adapter. Only poll readiness does. */
    if (was_escape_timeout || buffer_only) {
#ifdef _WIN32
        if (conpty_trace_this_drain) {
            MMLLOG_INFO(context->log->logger,
                "ConPTY terminal drain skipped ReadFile: reason=%s parser_length=%lu",
                was_escape_timeout ? "escape-timeout" : "buffer-only",
                (unsigned long)context->parser.length);
        }
#endif
        return CDIN_FRONTEND_TUI_IO_AGAIN;
    }

#ifdef _WIN32
    if (conpty_trace_this_drain) {
        HANDLE trace_input = GetStdHandle(STD_INPUT_HANDLE);
        DWORD trace_mode = 0u;
        DWORD trace_pending = 0u;
        BOOL trace_mode_ok = GetConsoleMode(trace_input, &trace_mode);
        BOOL trace_pending_ok = GetNumberOfConsoleInputEvents(
            trace_input, &trace_pending);
        MMLLOG_INFO(context->log->logger,
            "ConPTY terminal ReadFile begin: input=%p mode_ok=%d mode=0x%08lx pending_ok=%d pending=%lu",
            (void *)trace_input, (int)trace_mode_ok, (unsigned long)trace_mode,
            (int)trace_pending_ok, (unsigned long)trace_pending);
    }
#endif
#ifdef _WIN32
    if (cdin_tui_ensure_raw_input_mode(context, "before-terminal-read") != 0)
        return CDIN_FRONTEND_TUI_IO_FAILURE;
#endif
    amount = context->terminal.read(context->terminal.context, bytes, sizeof(bytes));
#ifdef _WIN32
    {
        static unsigned int conpty_read_trace_count = 0u;
        if (conpty_read_trace_count < 32u) {
            DWORD read_error = amount < 0 ? GetLastError() : ERROR_SUCCESS;
            DWORD mode = 0u;
            DWORD pending = 0u;
            BOOL mode_ok = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode);
            BOOL pending_ok = GetNumberOfConsoleInputEvents(
                GetStdHandle(STD_INPUT_HANDLE), &pending);
            MMLLOG_INFO(context->log->logger,
                "ConPTY terminal ReadFile result: amount=%ld error=%lu mode_ok=%d mode=0x%08lx pending_ok=%d pending=%lu",
                (long)amount, (unsigned long)read_error, (int)mode_ok,
                (unsigned long)mode, (int)pending_ok, (unsigned long)pending);
            conpty_read_trace_count++;
        }
    }
#endif
    if (amount == 0) {
#ifdef _WIN32
        MMLLOG_WARN(context->log->logger, "TUI terminal read returned zero bytes");
        return CDIN_FRONTEND_TUI_IO_AGAIN;
#else
        return CDIN_FRONTEND_TUI_IO_EOF;
#endif
    }
#ifdef _WIN32
    if (amount < 0 && GetLastError() == ERROR_NO_DATA) {
        return CDIN_FRONTEND_TUI_IO_AGAIN;
    }
#else
    if (amount < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        return CDIN_FRONTEND_TUI_IO_AGAIN;
    }
#endif
    if (amount < 0 || (size_t)amount > sizeof(bytes)) {
#ifdef _WIN32
        MMLLOG_ERROR(context->log->logger,
                     "TUI terminal read failed: win32_error=%lu",
                     (unsigned long)GetLastError());
#endif
        return CDIN_FRONTEND_TUI_IO_FAILURE;
    }
#ifdef _WIN32
    cdin_tui_log_control_input(context, bytes, (size_t)amount);
#endif
    if (cdin_frontend_input_parser_feed(&context->parser, bytes, (size_t)amount) ==
        CDIN_FRONTEND_INPUT_PARSER_LIMIT_EXCEEDED) {
        cdin_frontend_input_parser_init(&context->parser);
        MMLLOG_WARN(context->log->logger, "TUI discarded terminal input after parser capacity was exceeded");
        return CDIN_FRONTEND_TUI_IO_AGAIN;
    }
    if (cdin_tui_parse_pending(context, max_items, &processed) != 0) {
        MMLLOG_ERROR(context->log->logger, "TUI input parser failed after terminal read");
        return CDIN_FRONTEND_TUI_IO_FAILURE;
    }
    if (processed == 0u) return CDIN_FRONTEND_TUI_IO_AGAIN;
    if (processed == max_items && context->parser.length != 0u) {
        context->parser_ready_pending = 1;
    }
#ifdef _WIN32
    /* Do not issue a second blocking console read from the same readiness
     * notification; let the owner loop drain the Backend first. */
    context->terminal_buffer_only = 1;
#endif
    *out_processed = processed;
    return CDIN_FRONTEND_TUI_IO_PROGRESS;
}

static cdin_frontend_tui_io_result cdin_tui_drain_backend(
    void *opaque, size_t max_items, size_t *out_processed)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    cdin_backend_status backend_status;
    size_t pumped = 0u;
    size_t processed = 0u;
    if (context == NULL || out_processed == NULL || max_items == 0u) {
        return CDIN_FRONTEND_TUI_IO_FAILURE;
    }
    *out_processed = 0u;
    backend_status = cdin_backend_pump(context->backend, max_items, &pumped);
    if (backend_status != CDIN_BACKEND_OK) {
        MMLLOG_ERROR(context->log->logger, "Backend pump failed in TUI loop: %s",
                     cdin_backend_status_name(backend_status));
        return CDIN_FRONTEND_TUI_IO_FAILURE;
    }
    while (processed < max_items &&
           cdin_backend_frontend_pending(context->transport.frontend) != 0u) {
        cdin_frontend_protocol_message_view message;
        cdin_frontend_protocol_status protocol_status;
        cdin_frontend_tui_model_status model_status;
        int committed = 0;
        protocol_status = cdin_frontend_session_receive(&context->session, &message);
        if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
            MMLLOG_ERROR(context->log->logger, "Frontend receive failed in TUI loop: %s",
                         cdin_frontend_protocol_status_name(protocol_status));
            return CDIN_FRONTEND_TUI_IO_FAILURE;
        }
        if (message.type == CDIN_FRONTEND_PROTOCOL_ERROR) {
            char code[64] = { 0 };
            char detail[256] = { 0 };
            size_t code_length = 0u;
            size_t detail_length = 0u;
            (void)cdin_frontend_protocol_payload_get_text(
                message.payload, message.payload_length, "code",
                code, sizeof(code), &code_length);
            (void)cdin_frontend_protocol_payload_get_text(
                message.payload, message.payload_length, "message",
                detail, sizeof(detail), &detail_length);
            MMLLOG_ERROR(context->log->logger,
                         "Backend rejected TUI input: code=%s message=%s",
                         code, detail);
        }
        if (context->defer_line_requests) {
            /* The ATTACH snapshot can arrive before this new process has
             * created its first document. Apply and ACK the snapshot now,
             * but do not ask Runtime for a view-line window until
             * document.new has established a real document version. */
            model_status = cdin_frontend_tui_model_apply_message(
                context->model, &message, &committed);
            if (model_status == CDIN_FRONTEND_TUI_MODEL_OK && committed &&
                message.type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
                if (context->session.last_flush_sequence == 0u ||
                    cdin_frontend_session_ack(
                        &context->session, context->session.last_flush_sequence) !=
                        CDIN_FRONTEND_PROTOCOL_OK) {
                    MMLLOG_ERROR(context->log->logger,
                                 "Initial TUI snapshot ACK failed");
                    return CDIN_FRONTEND_TUI_IO_FAILURE;
                }
            }
        } else {
            model_status = cdin_frontend_tui_receive(
                &context->session, context->model, &message, &committed);
            if (model_status == CDIN_FRONTEND_TUI_MODEL_STALE &&
                message.type == CDIN_FRONTEND_PROTOCOL_UI_FLUSH) {
                /* Runtime may publish a later UI revision before an older
                 * queued snapshot reaches this owner loop. The model keeps
                 * its newer committed state; ACK the stale flush so Backend
                 * can release that queue entry and continue publishing. */
                if (context->session.last_flush_sequence == 0u ||
                    cdin_frontend_session_ack(
                        &context->session, context->session.last_flush_sequence) !=
                        CDIN_FRONTEND_PROTOCOL_OK) {
                    MMLLOG_ERROR(context->log->logger,
                                 "Could not ACK stale TUI snapshot flush");
                    return CDIN_FRONTEND_TUI_IO_FAILURE;
                }
                model_status = CDIN_FRONTEND_TUI_MODEL_OK;
            }
        }
        if (model_status != CDIN_FRONTEND_TUI_MODEL_OK) {
            MMLLOG_ERROR(context->log->logger,
                         "TUI model rejected Backend message: type=%d status=%d",
                         (int)message.type, (int)model_status);
            return CDIN_FRONTEND_TUI_IO_FAILURE;
        }
        processed++;
    }
    if (cdin_backend_frontend_pending(context->transport.frontend) != 0u) {
        cdin_tui_backend_ready_set(context);
    }
    if (processed != 0u) {
        *out_processed = processed;
        return CDIN_FRONTEND_TUI_IO_PROGRESS;
    }
    if (pumped != 0u) {
        *out_processed = 1u;
        return CDIN_FRONTEND_TUI_IO_PROGRESS;
    }
    return CDIN_FRONTEND_TUI_IO_AGAIN;
}

static int cdin_tui_on_resize(void *opaque)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    uint32_t columns = 80u;
    uint32_t rows = 24u;
    cdin_frontend_protocol_status status;
    if (context == NULL) return -1;
    if (context->terminal.size(context->terminal.context, &columns, &rows) != 0 ||
        columns == 0u || rows == 0u) {
#ifdef _WIN32
        MMLLOG_ERROR(context->log->logger,
                     "TUI resize size query failed: win32_error=%lu",
                     (unsigned long)GetLastError());
#else
        MMLLOG_ERROR(context->log->logger,
                     "TUI resize size query failed: errno=%d", errno);
#endif
        return -1;
    }
    context->columns = columns;
    context->rows = rows;
    status = cdin_frontend_session_resize(&context->session, columns, rows);
    if (status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(context->log->logger, "Frontend resize failed: %s",
                     cdin_frontend_protocol_status_name(status));
        return -1;
    }
    cdin_tui_backend_ready_set(context);
    return 0;
}

static int cdin_tui_render_frame(void *opaque)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    cdin_frontend_tui_frame frame;
    cdin_frontend_tui_model_status status;
    if (context == NULL || context->model == NULL || !context->terminal.active) return -1;
    status = cdin_frontend_tui_model_get_frame(context->model, &frame);
    if (status != CDIN_FRONTEND_TUI_MODEL_OK) return -1;
    frame.title = context->title;
    if (frame.status == NULL || frame.status[0] == '\0') frame.status = context->help_status;
    if (frame.mode == NULL || frame.mode[0] == '\0') frame.mode = "NORMAL";
    return cdin_frontend_tui_render(&context->terminal, &frame, NULL) ==
        CDIN_FRONTEND_TUI_OK ? 0 : -1;
}

static void cdin_tui_shutdown_loop(void *opaque, cdin_frontend_tui_loop_status reason)
{
    cdin_tui_context *context = (cdin_tui_context *)opaque;
    if (context == NULL || context->shutdown_called) return;
    context->shutdown_called = 1;
    if (context->session_initialized &&
        context->session.state == CDIN_FRONTEND_SESSION_ATTACHED) {
        cdin_frontend_protocol_status status =
            cdin_frontend_session_detach(&context->session);
        if (status != CDIN_FRONTEND_PROTOCOL_OK) {
            MMLLOG_WARN(context->log->logger, "Frontend detach during TUI shutdown failed: %s",
                        cdin_frontend_protocol_status_name(status));
        }
    }
    if (context->model != NULL) {
        cdin_frontend_tui_model_destroy(context->model);
        context->model = NULL;
    }
    if (context->terminal_opened) {
        cdin_frontend_terminal_close(&context->terminal);
        context->terminal_opened = 0;
    }
    if (reason != CDIN_FRONTEND_TUI_LOOP_OK) {
        MMLLOG_WARN(context->log->logger, "TUI event loop exited with status %d", (int)reason);
    }
}

static int cdin_tui_make_scratch_path(cdin_tui_context *context)
{
    unsigned long process_id = CDIN_SMOKE_PROCESS_ID();
    long long timestamp = (long long)time(NULL);
    unsigned int suffix;
    for (suffix = 0u; suffix < 100u; suffix++) {
        FILE *existing;
        int length = snprintf(context->scratch_path, sizeof(context->scratch_path),
                              "cdin-untitled-%lu-%lld-%u.cdin",
                              process_id, timestamp, suffix);
        if (length < 0 || (size_t)length >= sizeof(context->scratch_path)) return -1;
        existing = fopen(context->scratch_path, "rb");
        if (existing == NULL) return 0;
        (void)fclose(existing);
    }
    return -1;
}

static int cdin_tui_drain_initial_snapshot(cdin_tui_context *context)
{
    unsigned int idle_waits = 0u;
    if (context == NULL || context->model == NULL) return -1;
    for (;;) {
        size_t processed = 0u;
        size_t pending;
        cdin_frontend_tui_io_result result =
            cdin_tui_drain_backend(context, 256u, &processed);
        if (result == CDIN_FRONTEND_TUI_IO_FAILURE ||
            result == CDIN_FRONTEND_TUI_IO_EOF) return -1;
        pending = cdin_backend_frontend_pending(context->transport.frontend);
        if (pending == 0u &&
            cdin_frontend_tui_model_last_flush(context->model) != 0u) {
            return 0;
        }
        if (result == CDIN_FRONTEND_TUI_IO_AGAIN || processed == 0u) {
            uint32_t ready = 0u;
            if (++idle_waits > 40u) {
                MMLLOG_ERROR(context->log->logger,
                             "Timed out waiting for Backend's initial attached UI snapshot");
                return -1;
            }
            /* The attach projection may complete on a Runtime/Backend worker.
             * Use the same FE-019 wait source as the owner loop rather than
             * synchronously pumping a fixed number of times and guessing that
             * the queue is ready. A 250ms timeout bounds bootstrap failure
             * while still allowing a real wake pipe notification to win. */
            if (cdin_tui_wait(context, CDIN_FRONTEND_TUI_EVENT_ALL,
                              250, &ready) != 0) {
                MMLLOG_ERROR(context->log->logger,
                             "Readiness wait failed during initial Backend snapshot");
                return -1;
            }
            if ((ready & CDIN_FRONTEND_TUI_EVENT_TERMINATE) != 0u ||
                cdin_tui_termination_requested(context)) {
                MMLLOG_WARN(context->log->logger,
                            "TUI shutdown requested while waiting for initial UI snapshot");
                return -1;
            }
            if ((ready & CDIN_FRONTEND_TUI_EVENT_TERMINAL_READABLE) != 0u) {
                /* Preserve terminal bytes for the normal owner loop; do not
                 * dispatch editing input before the scratch document exists. */
                context->parser_ready_pending = 1;
            }
            if ((ready & CDIN_FRONTEND_TUI_EVENT_RESIZE) != 0u &&
                cdin_tui_on_resize(context) != 0) {
                return -1;
            }
        }
    }
}
int cdin_frontend_tui_launch(const cdin_options *options, cdin_log *log)
{
    const char *experimental_tui = getenv("CDIN_ENABLE_EXPERIMENTAL_TUI");
    if (experimental_tui == NULL || strcmp(experimental_tui, "1") != 0) {
        (void)fprintf(stderr,
            "[CDIN] interactive TUI launch is gated until native readiness and PTY tests pass\\n");
        return 3;
    }
    cdin_tui_context context;
    cdin_backend_config config;
    cdin_backend_status backend_status;
    cdin_frontend_terminal_status terminal_status;
    cdin_frontend_protocol_status protocol_status;
    cdin_frontend_protocol_message_view hello_ack;
    cdin_frontend_tui_event_loop loop;
    size_t processed = 0u;
    size_t loaded_extensions = 0u;
    int result = EXIT_FAILURE;
    int backend_created = 0;
    const char *runtime_root;
    const char *runtime_entry;

    if (options == NULL || log == NULL || log->logger == NULL) return EXIT_FAILURE;
    memset(&context, 0, sizeof(context));
    context.log = log;
#ifndef _WIN32
    context.wake_read = -1;
    context.wake_write = -1;
#endif
    context.transport.backend = NULL;
    cdin_frontend_input_parser_init(&context.parser);
    terminal_status = cdin_frontend_terminal_open(&context.terminal);
    if (terminal_status != CDIN_FRONTEND_TERMINAL_OK) {
#ifdef _WIN32
        {
            HANDLE input_handle = GetStdHandle(STD_INPUT_HANDLE);
            HANDLE output_handle = GetStdHandle(STD_OUTPUT_HANDLE);
            DWORD input_mode = 0u, output_mode = 0u;
            DWORD input_type = input_handle == NULL || input_handle == INVALID_HANDLE_VALUE
                ? FILE_TYPE_UNKNOWN : GetFileType(input_handle);
            DWORD output_type = output_handle == NULL || output_handle == INVALID_HANDLE_VALUE
                ? FILE_TYPE_UNKNOWN : GetFileType(output_handle);
            BOOL input_console = FALSE, output_console = FALSE;
            DWORD input_error = ERROR_SUCCESS, output_error = ERROR_SUCCESS;
            if (input_handle != NULL && input_handle != INVALID_HANDLE_VALUE) {
                input_console = GetConsoleMode(input_handle, &input_mode);
                if (!input_console) input_error = GetLastError();
            }
            if (output_handle != NULL && output_handle != INVALID_HANDLE_VALUE) {
                output_console = GetConsoleMode(output_handle, &output_mode);
                if (!output_console) output_error = GetLastError();
            }
            (void)fprintf(stderr,
                "cdin: Windows terminal diagnostic status=%d stdin=%p type=%lu console=%d mode=0x%08lx error=%lu stdout=%p type=%lu console=%d mode=0x%08lx error=%lu\n",
                (int)terminal_status, (void *)input_handle, (unsigned long)input_type,
                (int)input_console, (unsigned long)input_mode, (unsigned long)input_error,
                (void *)output_handle, (unsigned long)output_type,
                (int)output_console, (unsigned long)output_mode, (unsigned long)output_error);
        }
#endif
        (void)fprintf(stderr,
            "cdin: frontend 'tui' is not launchable: interactive terminal setup failed (%d)\n",
            (int)terminal_status);
        return 3;
    }
    context.terminal_opened = 1;
#ifdef _WIN32
    {
        HANDLE terminal_input = GetStdHandle(STD_INPUT_HANDLE);
        if (terminal_input == NULL || terminal_input == INVALID_HANDLE_VALUE ||
            !GetConsoleMode(terminal_input, &context.terminal_input_mode)) {
            MMLLOG_ERROR(log->logger,
                         "Could not capture the active Windows TUI input mode: win32_error=%lu",
                         (unsigned long)GetLastError());
            goto cleanup;
        }
        context.terminal_input_mode_valid = 1;
        MMLLOG_INFO(log->logger,
                    "Captured Windows TUI raw input mode: mode=0x%08lx",
                    (unsigned long)context.terminal_input_mode);
    }
    cdin_tui_trace_console_state(&context, "after-terminal-open");
#endif
    if (cdin_tui_create_wakeup_source(&context) != 0 ||
        cdin_tui_install_termination_handler(&context) != 0) {
        MMLLOG_ERROR(log->logger, "Could not initialize TUI wakeup and signal sources");
        goto cleanup;
    }
#ifdef _WIN32
    cdin_tui_trace_console_state(&context, "after-wakeup-init");
#endif

    runtime_root = options->runtime_root;
    if (runtime_root == NULL || runtime_root[0] == '\0') runtime_root = getenv("CDIN_RUNTIME_ROOT");
    if (runtime_root == NULL || runtime_root[0] == '\0') runtime_root = CDIN_DEFAULT_RUNTIME_ROOT;
    runtime_entry = options->runtime_entry != NULL ? options->runtime_entry : "cdin.runtime";

    cdin_backend_config_init(&config);
    config.runtime_root = runtime_root;
    config.runtime_entry = runtime_entry;
    config.extension_source_root = options->extension_root;
    config.enable_lua = 1;
    config.enable_headless_protocol = 1;
    config.log_output = CDIN_BACKEND_LOG_OUTPUT_CALLBACK;
#ifdef _WIN32
    /* TRACE is temporary in this smoke diagnostic: capture each Backend
     * startup boundary without forwarding the extra records to the INFO-only
     * user-facing logger. */
    config.log_level = CDIN_BACKEND_LOG_TRACE;
#else
    config.log_level = CDIN_BACKEND_LOG_INFO;
#endif
    config.log_callback = cdin_tui_backend_log_sink;
    config.log_context = &context;
    config.wakeup_callback = cdin_tui_backend_wakeup;
    config.wakeup_context = &context;

    backend_status = cdin_backend_create(&config, &context.backend);
    if (backend_status != CDIN_BACKEND_OK) {
        MMLLOG_ERROR(log->logger, "Backend create failed for TUI: %s",
                     cdin_backend_status_name(backend_status));
        goto cleanup;
    }
    backend_created = 1;
#ifdef _WIN32
    cdin_tui_trace_console_state(&context, "after-backend-create");
#endif
    backend_status = cdin_backend_start(context.backend);
    if (backend_status != CDIN_BACKEND_OK) {
        MMLLOG_ERROR(log->logger, "Backend start failed for TUI: %s",
                     cdin_backend_status_name(backend_status));
        goto cleanup;
    }
#ifdef _WIN32
    if (cdin_tui_ensure_raw_input_mode(&context, "after-backend-start") != 0)
        goto cleanup;
    cdin_tui_trace_console_state(&context, "after-backend-start");
#endif
    if (cdin_frontend_extensions_load(
            context.backend, options, log, &loaded_extensions) != 0) {
        MMLLOG_ERROR(log->logger, "Could not load the requested trusted Runtime extensions for TUI");
        goto cleanup;
    }
#ifdef _WIN32
    cdin_tui_trace_console_state(&context, "after-extension-load");
#endif
    backend_status = cdin_backend_pump(context.backend, 64u, &processed);
    if (backend_status != CDIN_BACKEND_OK) {
        MMLLOG_ERROR(log->logger, "Backend initial pump failed for TUI: %s",
                     cdin_backend_status_name(backend_status));
        goto cleanup;
    }

    context.transport.backend = context.backend;
    context.transport.incoming = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    context.transport.outgoing = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    context.client_buffer = (uint8_t *)malloc(CDIN_SMOKE_FRAME_CAPACITY);
    if (context.transport.incoming == NULL || context.transport.outgoing == NULL ||
        context.client_buffer == NULL) {
        MMLLOG_ERROR(log->logger, "Could not allocate Frontend TUI protocol buffers");
        goto cleanup;
    }
    backend_status = cdin_backend_frontend_open(context.backend, &context.transport.frontend);
    if (backend_status != CDIN_BACKEND_OK) {
        MMLLOG_ERROR(log->logger, "Backend frontend open failed for TUI: %s",
                     cdin_backend_status_name(backend_status));
        goto cleanup;
    }
    context.io.context = &context.transport;
    context.io.read = cdin_inproc_read;
    context.io.write = cdin_inproc_write;
    protocol_status = cdin_frontend_client_init(&context.client, &context.io,
        context.client_buffer, CDIN_SMOKE_FRAME_CAPACITY, CDIN_SMOKE_FRAME_BYTES);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) {
        MMLLOG_ERROR(log->logger, "Frontend TUI client init failed: %s",
                     cdin_frontend_protocol_status_name(protocol_status));
        goto cleanup;
    }
    cdin_frontend_session_init(&context.session, &context.client, log->logger, "cdin-tui");
    context.session_initialized = 1;
    protocol_status = cdin_frontend_session_set_capabilities(&context.session, 0u);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) goto protocol_failure;
    protocol_status = cdin_frontend_session_hello(&context.session);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) goto protocol_failure;
    protocol_status = cdin_frontend_session_receive(&context.session, &hello_ack);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK ||
        hello_ack.type != CDIN_FRONTEND_PROTOCOL_HELLO_ACK ||
        !context.session.driver) goto protocol_failure;

    if (context.terminal.size(context.terminal.context,
                              &context.columns, &context.rows) != 0 ||
        context.columns == 0u || context.rows == 0u) {
        context.columns = 80u;
        context.rows = 24u;
    }
    protocol_status = cdin_frontend_session_attach(&context.session, "view-1", "cells",
        context.columns, context.rows);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) goto protocol_failure;
    context.model = cdin_frontend_tui_model_create("view-1", 32u, log->logger);
    if (context.model == NULL) {
        MMLLOG_ERROR(log->logger, "Could not create Frontend TUI semantic model");
        goto cleanup;
    }
    /* ATTACH initially publishes an empty view. Do not trigger a line-window
     * request for that view until the first Runtime document is created. */
    context.defer_line_requests = 1;
    if (cdin_tui_drain_initial_snapshot(&context) != 0) {
        context.defer_line_requests = 0;
        MMLLOG_ERROR(log->logger, "Frontend TUI could not apply the initial attached snapshot");
        goto cleanup;
    }
#ifdef _WIN32
    cdin_tui_trace_console_state(&context, "after-initial-snapshot");
#endif
    context.defer_line_requests = 0;
    if (cdin_tui_make_scratch_path(&context) != 0) {
        MMLLOG_ERROR(log->logger, "Could not allocate a unique scratch document path");
        goto cleanup;
    }
    {
        int title_length = snprintf(context.title, sizeof(context.title),
                                    "CDIN | %s", context.scratch_path);
        int help_length = snprintf(context.help_status, sizeof(context.help_status),
            "Ctrl+S Save   Ctrl+Z Undo   Ctrl+Shift+Z Redo   Ctrl+Q Quit");
        if (title_length < 0 || (size_t)title_length >= sizeof(context.title) ||
            help_length < 0 || (size_t)help_length >= sizeof(context.help_status)) {
            goto cleanup;
        }
    }
    protocol_status = cdin_frontend_session_request_command(
        &context.session, "document.new", context.scratch_path);
    if (protocol_status != CDIN_FRONTEND_PROTOCOL_OK) goto protocol_failure;
#ifdef _WIN32
    cdin_tui_trace_console_state(&context, "after-document-new");
#endif
    cdin_tui_backend_ready_set(&context);

    memset(&loop, 0, sizeof(loop));
    loop.context = &context;
    loop.wait = cdin_tui_wait;
    loop.drain_terminal = cdin_tui_drain_terminal;
    loop.drain_backend = cdin_tui_drain_backend;
    loop.on_resize = cdin_tui_on_resize;
    loop.render = cdin_tui_render_frame;
    loop.shutdown = cdin_tui_shutdown_loop;
    loop.max_items_per_source = 64u;
    loop.render_initial_frame = 1;
    {
        cdin_frontend_tui_loop_status loop_status =
            cdin_frontend_tui_event_loop_run(&loop);
        result = loop_status == CDIN_FRONTEND_TUI_LOOP_OK ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    goto cleanup;

protocol_failure:
    MMLLOG_ERROR(log->logger, "Frontend TUI session setup failed: %s",
                 cdin_frontend_protocol_status_name(protocol_status));
cleanup:
    if (!context.shutdown_called) {
        cdin_tui_shutdown_loop(&context,
            result == EXIT_SUCCESS ? CDIN_FRONTEND_TUI_LOOP_OK : CDIN_FRONTEND_TUI_LOOP_IO_ERROR);
    }
    if (context.transport.frontend != NULL) {
        backend_status = cdin_backend_frontend_close(context.transport.frontend);
        if (backend_status != CDIN_BACKEND_OK) {
            MMLLOG_ERROR(log->logger, "Backend frontend close failed during TUI shutdown: %s",
                         cdin_backend_status_name(backend_status));
            result = EXIT_FAILURE;
        }
        context.transport.frontend = NULL;
    }
    if (backend_created && loaded_extensions != 0u &&
        cdin_frontend_extensions_unload(
            context.backend, options, log, loaded_extensions) != 0) {
        MMLLOG_ERROR(log->logger, "One or more trusted Runtime extensions failed to unload after TUI");
        result = EXIT_FAILURE;
    }
    if (backend_created) {
        backend_status = cdin_backend_shutdown(context.backend, 0);
        if (backend_status != CDIN_BACKEND_OK) {
            MMLLOG_ERROR(log->logger, "Backend shutdown failed after TUI: %s",
                         cdin_backend_status_name(backend_status));
            result = EXIT_FAILURE;
        }
        cdin_backend_destroy(context.backend);
        context.backend = NULL;
    }
    cdin_tui_restore_termination_handler(&context);
    cdin_tui_destroy_wakeup_source(&context);
    free(context.client_buffer);
    free(context.transport.outgoing);
    free(context.transport.incoming);
    return result;
}

