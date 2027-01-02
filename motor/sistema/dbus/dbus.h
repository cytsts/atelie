// SPDX-License-Identifier: MIT
// O pouco do D-Bus que a nativefiledialog-extended chama, para pedir ao sistema a janela de arquivos dele (editor/externos).
// Só as declarações, com os nomes, os números e as medidas da biblioteca do sistema (libdbus-1.so.3): assim ninguém precisa do pacote de
// desenvolvimento. Se uma versão nova chamar outra função, declarar aqui. O teste `system-dialog` conversa com um D-Bus de verdade e cobra que isto confere.
#pragma once
#include <stdarg.h>                                         // a biblioteca de verdade também o traz, e há quem conte com isso
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef uint32_t dbus_uint32_t;
typedef uint32_t dbus_bool_t;
typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;
typedef enum { DBUS_BUS_SESSION, DBUS_BUS_SYSTEM, DBUS_BUS_STARTER } DBusBusType;
typedef struct DBusError {
    const char *name, *message;
    unsigned int bits;
    void* room;
} DBusError;
typedef struct DBusMessageIter {                            // fica na pilha de quem chama: não pode ser menor que a da biblioteca, que tem 72 bytes
    void* pointers[2];
    dbus_uint32_t number;
    int numbers[9];
    void* room[4];
} DBusMessageIter;

#define DBUS_TIMEOUT_INFINITE ((int)0x7fffffff)
#define DBUS_TYPE_INVALID ((int)0)
#define DBUS_TYPE_BYTE ((int)'y')
#define DBUS_TYPE_BOOLEAN ((int)'b')
#define DBUS_TYPE_UINT32 ((int)'u')
#define DBUS_TYPE_STRING ((int)'s')
#define DBUS_TYPE_OBJECT_PATH ((int)'o')
#define DBUS_TYPE_ARRAY ((int)'a')
#define DBUS_TYPE_VARIANT ((int)'v')
#define DBUS_TYPE_STRUCT ((int)'r')
#define DBUS_TYPE_DICT_ENTRY ((int)'e')

void dbus_error_init(DBusError*);
void dbus_error_free(DBusError*);
void dbus_move_error(DBusError* from, DBusError* to);
dbus_bool_t dbus_error_is_set(const DBusError*);
DBusConnection* dbus_bus_get(DBusBusType, DBusError*);
const char* dbus_bus_get_unique_name(DBusConnection*);
void dbus_bus_add_match(DBusConnection*, const char* rule, DBusError*);
void dbus_bus_remove_match(DBusConnection*, const char* rule, DBusError*);
void dbus_connection_unref(DBusConnection*);
dbus_bool_t dbus_connection_read_write(DBusConnection*, int milliseconds);
DBusMessage* dbus_connection_pop_message(DBusConnection*);
DBusMessage* dbus_connection_send_with_reply_and_block(DBusConnection*, DBusMessage*, int milliseconds, DBusError*);
DBusMessage* dbus_message_new_method_call(const char* name, const char* path, const char* interface, const char* method);
void dbus_message_unref(DBusMessage*);
dbus_bool_t dbus_message_is_signal(DBusMessage*, const char* interface, const char* signal);
dbus_bool_t dbus_message_iter_init(DBusMessage*, DBusMessageIter*);
void dbus_message_iter_init_append(DBusMessage*, DBusMessageIter*);
dbus_bool_t dbus_message_iter_next(DBusMessageIter*);
int dbus_message_iter_get_arg_type(DBusMessageIter*);
void dbus_message_iter_get_basic(DBusMessageIter*, void* value);
int dbus_message_iter_get_element_count(DBusMessageIter*);
void dbus_message_iter_recurse(DBusMessageIter*, DBusMessageIter* inside);
dbus_bool_t dbus_message_iter_append_basic(DBusMessageIter*, int type, const void* value);
dbus_bool_t dbus_message_iter_open_container(DBusMessageIter*, int type, const char* signature, DBusMessageIter* inside);
dbus_bool_t dbus_message_iter_close_container(DBusMessageIter*, DBusMessageIter* inside);
#ifdef __cplusplus
}
#endif
