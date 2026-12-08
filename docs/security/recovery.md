# Authentication Recovery

Corrupt or incomplete root credentials are never overwritten automatically. The OS enters a controlled halt instead of creating a replacement root account.

UID state and account records are written through temporary `.tmp` files and verified before replacement. CFS has no atomic rename primitive, so interrupted writes can leave a `.tmp` recovery copy or require manual filesystem recovery. Future work should add VFS rename/atomic replace support.

RDRAND is required for protected password account creation. Passwordless setup remains available at the administrator's choice.
