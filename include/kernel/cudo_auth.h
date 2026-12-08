#ifndef KERNEL_CUDO_AUTH_H
#define KERNEL_CUDO_AUTH_H
#include <stdbool.h>
bool cudo_session_authorized(void);
void cudo_session_set_authorized(bool authorized);
bool cudo_require_authorization(void);
bool cudo_authorize_interactive(void);
#endif
