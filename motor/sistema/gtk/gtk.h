// SPDX-License-Identifier: MIT
// O pouco do GTK 3 que o motor chama: a janela de aviso de `errorMessagePopup` e o `gtk_init` de `LinuxMain`.
// Só as declarações, com os nomes e os números da biblioteca do sistema (libgtk-3.so.0): assim ninguém precisa do pacote de
// desenvolvimento, que são uns 660 cabeçalhos. Se uma versão nova do motor chamar outra função, declarar aqui.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef int gint;
typedef gint gboolean;
typedef char gchar;
typedef struct _GMainContext GMainContext;
typedef struct _GtkWidget GtkWidget;
typedef struct _GtkWindow GtkWindow;
typedef struct _GtkDialog GtkDialog;
typedef enum { GTK_DIALOG_MODAL = 1 << 0, GTK_DIALOG_DESTROY_WITH_PARENT = 1 << 1, GTK_DIALOG_USE_HEADER_BAR = 1 << 2 } GtkDialogFlags;
typedef enum { GTK_MESSAGE_INFO, GTK_MESSAGE_WARNING, GTK_MESSAGE_QUESTION, GTK_MESSAGE_ERROR, GTK_MESSAGE_OTHER } GtkMessageType;
typedef enum { GTK_BUTTONS_NONE, GTK_BUTTONS_OK, GTK_BUTTONS_CLOSE, GTK_BUTTONS_CANCEL, GTK_BUTTONS_YES_NO, GTK_BUTTONS_OK_CANCEL } GtkButtonsType;
#define GTK_WIDGET(x) ((GtkWidget*)(x))
#define GTK_WINDOW(x) ((GtkWindow*)(x))
#define GTK_DIALOG(x) ((GtkDialog*)(x))
void gtk_init(int* argc, char*** argv);
GtkWidget* gtk_message_dialog_new(GtkWindow* de, GtkDialogFlags, GtkMessageType, GtkButtonsType, const gchar* formato, ...);
void gtk_window_set_title(GtkWindow*, const gchar*);
gint gtk_dialog_run(GtkDialog*);
void gtk_widget_destroy(GtkWidget*);
gboolean g_main_context_iteration(GMainContext*, gboolean pode_esperar);
#ifdef __cplusplus
}
#endif
