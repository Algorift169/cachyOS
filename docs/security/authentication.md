# CachyOS Authentication

CachyOS authenticates by persistent three-digit UID. A root account uses UID 001. Guest accounts use UID 100–199.

## Storage

Account records are stored on CFS under `/system/services/auth`:

- `/system/services/auth/root.auth`
- `/system/services/auth/guests/<uid>.auth`
- `/system/services/auth/uid.state`

Records contain a username, UID, account type, password mode, 16-byte salt, 32-byte hash, iteration count, and disabled state. Plaintext passwords are never stored.

## Password hashing

Passwords use PBKDF2-HMAC-SHA256 with 4096 iterations and a 16-byte RDRAND-generated salt. If RDRAND is unavailable, protected account creation reports failure instead of weakening credential storage. Password verification uses constant-comparison of the final digest bytes and clears temporary buffers.

## Login

The login screen appears after the root filesystem and authentication storage initialize. A missing root record enters first-boot setup. A corrupt root record enters recovery and does not overwrite the damaged record.

## Passwordless root

A passwordless root record contains `PASSWORDLESS=true`. Login still requires UID 001. CUDO passwordless authorization requires an explicit `cudo` invocation or `cudo <command>` invocation.
