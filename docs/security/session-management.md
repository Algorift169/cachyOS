# Session Management

A session is created only after successful UID/password authentication. It stores the active account UID, username, account type, login tick, and CUDO state.

The shell remains unavailable until login completes. `logout` ends the session and clears CUDO authorization. VFS credentials are reset to root 0 during logout and later set according to the authenticated account for ordinary operations.
