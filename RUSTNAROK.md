# rathena for rustnarok-client

This branch (`rustnarok`) is upstream rathena set up for rustnarok-client, a native macOS Ragnarok Online client.
The client speaks the 2022-04-06 main client's protocol and sends its packets without obfuscation. The changes
from upstream:

- `src/custom/defines_pre.hpp`: `#define PACKETVER 20220406` (no `--enable-packetver` needed).
- `src/config/packets.hpp`: packet obfuscation off.
- `conf/import-tmpl/char_conf.txt`: `pincode_enabled: no` (the client has no PIN window yet).
- `conf/import-tmpl/login_conf.txt`: `new_account: yes` (log in as `name_M` or `name_F` with a new password to
  make an account).

The `import-tmpl` files become `conf/import/` on the first build. On a server built before, add those two lines to
`conf/import/` yourself.

## Building on macOS (Apple Silicon)

Use the arm64 Homebrew in `/opt/homebrew`. An x86_64 Homebrew in `/usr/local` gives libraries the arm64 linker
skips.

```bash
/opt/homebrew/bin/brew install mysql mysql-client pcre
```

```bash
export PATH=/opt/homebrew/bin:/opt/homebrew/opt/mysql-client/bin:$PATH
```

```bash
./configure --with-pcre=/opt/homebrew/opt/pcre
```

```bash
make server
```

## Database

The servers use rathena's default database settings (`conf/inter_athena.conf`): database `ragnarok`, user
`ragnarok` with password `ragnarok`, on localhost.

```bash
mysqld_safe --datadir=/opt/homebrew/var/mysql
```

(`brew services start mysql` works too, where launch agents are allowed.)

```bash
mysql -u root -e "CREATE DATABASE ragnarok; CREATE USER 'ragnarok'@'localhost' IDENTIFIED BY 'ragnarok'; CREATE USER 'ragnarok'@'127.0.0.1' IDENTIFIED BY 'ragnarok'; GRANT ALL ON ragnarok.* TO 'ragnarok'@'localhost'; GRANT ALL ON ragnarok.* TO 'ragnarok'@'127.0.0.1';"
```

```bash
for file in main logs web roulette_default_data; do mysql -u root ragnarok < sql-files/$file.sql; done
```

Item and monster data come from the YAML databases, so the item/mob `.sql` files aren't needed.

## Running

```bash
./athena-start start --enlog
```

Logs go to `log/`. The login server listens on 6900, char on 6121, map on 5121 and web on 8888. `./athena-start
stop` stops them.

Accounts: with `new_account: yes`, log in once as `name_M` (or `name_F`) with the password to make it. A GM account
is a row in `login` with `group_id` 99. The inter-server account is upstream's default (`s1`/`p1`); change it in the
`login` table and `conf/import/char_conf.txt` / `map_conf.txt` for anything beyond local testing.

## Keeping the client in step

The client keeps a table of every packet length this server uses, generated from these sources by its
`tools/packet-lengths/run.sh`. Regenerate that table after merging upstream changes that touch packets.
