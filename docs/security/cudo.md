# CUDO Authorization

CUDO is a session-bound administrative authorization mechanism. Root login alone does not authorize CUDO.

- `cudo` prompts for the authenticated root credential and caches authorization for the session.
- `cudo <command> [arguments]` authorizes and executes the command.
- Guest sessions are rejected.
- Authorization is revoked by `logout`, session switching, and reboot.
- Passwordless root still requires explicit CUDO invocation.

Protected CED paths include `/system`, `/boot`, `/cudo`, and `/recovery`. CED prompts for CUDO before opening or creating protected files.

The current OS has no userspace privilege boundary comparable to a hardware-enforced page-per-process model. VFS credentials and protected operation APIs provide the application-level boundary until complete role-based enforcement is implemented.
