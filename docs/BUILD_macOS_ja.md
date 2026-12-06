# macOSでのビルドと実行

Rogue 5.3 JECはApple Silicon（arm64）とIntel（x86_64）のmacOSを対象としています。

## 必要なもの

- ターミナル（UTF-8、80列×24行以上）
- Xcode Command Line Tools（Cコンパイラとmake）

Command Line Toolsが入っていなければ、次のコマンドでインストールします。

```sh
xcode-select --install
```

## ビルド・起動

ソースを展開したディレクトリで実行します。

```sh
make
./src/rogue53
```

macOSでは標準のcursesライブラリを使用します。通常は追加のビルドオプションは不要です。

日本語または英語で起動する場合：

```sh
ROGUEOPTS=language=ja ./src/rogue53
ROGUEOPTS=language=en ./src/rogue53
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
