# Linuxでのビルドと実行

## 必要なもの

- Cコンパイラ（GCCまたはClang）
- GNU make
- UTF-8対応のwide-character ncurses（`ncursesw`）と開発用ヘッダー
- 80列×24行以上の端末とUTF-8ロケール

Debian / Ubuntu系でのインストール例：

```sh
sudo apt update
sudo apt install build-essential libncurses-dev
```

## ビルド・起動

ソースを展開したディレクトリで実行します。

```sh
make
./src/rogue53
```

日本語・英語の指定：

```sh
ROGUEOPTS=language=ja ./src/rogue53
ROGUEOPTS=language=en ./src/rogue53
```

Linuxでは `ncursesw` をリンクします。標準以外の場所にヘッダーやライブラリがある場合は、必要に応じて `CPPFLAGS`、`LDFLAGS`、`CRLIB` を指定できます。

```sh
make CPPFLAGS=-I/path/to/include CRLIB='-L/path/to/lib -lncursesw'
```

`make info` でビルド設定を確認できます。`make man` で日本語・英語のmanページだけを生成できます。`make clean` でビルドファイルを削除できます。

セーブ・再開と操作方法は[README](../README.md)と[日本語の案内書](../rogue_ja.txt)を参照してください。

## インストール

`make install` で `/usr/local/bin/rogue53` と日本語・英語のmanページをインストールできます。書き込み権限が必要な場合は、適切な権限で実行してください。ホームディレクトリにインストールする場合：

```sh
make install PREFIX="$HOME/.local"
"$HOME/.local/bin/rogue53"
make uninstall PREFIX="$HOME/.local"
```

`DESTDIR` による一時配置、`PROG`／`PROGRAM` による実行名の変更にも対応しています。アンインストールでは実行ファイルとmanページだけを削除します。セーブとスコアは削除しません。
