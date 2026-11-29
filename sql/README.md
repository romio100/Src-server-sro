# Three-database SQL Server scripts (Phase 2 — design only)

**Status: NOT EXECUTED.** These scripts are prepared for review. No database was
created during Phase 1 or Phase 2. Do not run them until the Phase 1 audit and
the Phase 2 schema design have been reviewed and Phase 3 is explicitly approved.

Target instance: `tcp:127.0.0.1,54827` (SQL Server 2022 Express,
`DESKTOP-I15QN6A\SQLEXPRESS`), Windows trusted authentication, ODBC Driver 17.

## Databases

| Database | Purpose |
| --- | --- |
| `SRO_ACCOUNT` | accounts, password digests, status, verification/creation procedures |
| `SRO_SHARED` | shard metadata, sessions, characters, Media.pk2 staging |
| `SRO_SHARED_LOG` | login/logout audit, protocol events, errors, operational events |

Exactly three databases. No fourth database is created or required at runtime.
`master` is used only by the provisioning script to issue `CREATE DATABASE`; it
is not a server runtime dependency.

## Execution order (Phase 3, after review)

```bat
sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql\00_provision_databases.sql
sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql\SRO_ACCOUNT\V001__account_schema.sql
sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql\SRO_SHARED\V001__shared_schema.sql
sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql\SRO_SHARED\V002__seed_shard.sql
sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql\SRO_SHARED_LOG\V001__log_schema.sql
sqlcmd -S tcp:127.0.0.1,54827 -E -b -i sql\verify_schema.sql
```

`-b` makes `sqlcmd` return a non-zero exit code on any SQL error. Do not ignore a
failure and continue with later scripts; stop and report it.

## Safety properties

- No `DROP`, `ALTER`, `ATTACH`, `DETACH`, `RESTORE`, or `REPAIR`.
- No reference to `SILKROAD_R_ACCOUNT`, `SILKROAD_CERTIFICATION`,
  `SILKROAD_R_SHARD`, `SILKROAD_R_SHARD_LOG`, `_ev_account`, `_ev_shard`,
  `_ev_log`, or `ISRO_RECONSTRUCTION`.
- Existing target databases are left untouched; scripts are idempotent.
- No password is generated or stored by these scripts. Test-account creation is
  a separate, explicit Phase 3 operation performed only after `VerifyAccount`
  exists and is verified.
- Logs never store the plaintext password or a full 0x6102 payload.

## Versioning

Each database has `dbo.SchemaVersion(script_name, applied_at, notes)`. A script
records itself only after its objects are created successfully.
