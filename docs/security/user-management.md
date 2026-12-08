# User Management

## Account types

- Root UID 001–099; root creation is limited to UID 001.
- Guest UID 100–199; allocation is automatic and persisted.

Deleted guest UIDs are recorded in `uid.state` and are not silently reused.

## Shell commands

- `user add <username>` creates a guest account after CUDO authorization.
- `user list` lists root and guest accounts without hashes or salts.
- `user remove <uid>` removes only an inactive guest account after CUDO authorization.

Guest sessions cannot create or remove accounts. Guest filesystem access is constrained by VFS credentials and protected directory ownership.
