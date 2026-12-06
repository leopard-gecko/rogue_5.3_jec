# Rogue 5.3 JEC

**Rogue 5.3 JEC 001**

Rogueは、文字や記号で描かれた迷宮を探索するコンピューターRPGです。怪物と戦い、道具を使いながら迷宮の奥にある「イェンダーの魔除け」を探し、地上への帰還を目指します。

Rogue 5.3 JECは、1983年のRogue 5.3をmacOS・Linux・Windowsの端末で動くようにした、日本語・英語切替版です。ゲームのルールと英語のメッセージはRogue 5.3に基づいています。日本語・絵文字などの入出力に対応しています。

[English README](README_en.md)

## 動作環境

- macOS（Apple Silicon／Intel）、Linux、Windows 10／11（64ビット）
- UTF-8対応の端末（80列×24行以上）
- ソースからビルドする場合は、Cコンパイラ、GNU make、cursesライブラリ

WindowsではWindows TerminalとPDCursesModのVTバックエンドを使用します。

## ビルドと起動

ソースを展開したディレクトリで次のコマンドを実行します。

```sh
make
./src/rogue53
```

詳細な手順：[macOS](docs/BUILD_macOS_ja.md) / [Linux](docs/BUILD_Linux_ja.md) / [Windows](docs/BUILD_Windows_ja.md)

Windows用配布ZIPはMSYS2 UCRT64で `make dist.win` を実行すると作成できます。Windowsでは `src/rogue53.exe` を起動します。

ビルド設定の確認は `make info`、manページのみの生成は `make man`、ビルドファイルの削除は `make clean` です。

## インストールと削除

macOS/Linuxでは `make install` で実行ファイルをインストールできます。標準のインストール先は `/usr/local/bin/rogue53` です。書き込み権限が必要な場合は、適切な権限で実行してください。

ホームディレクトリにインストールする例：

```sh
make install PREFIX="$HOME/.local"
"$HOME/.local/bin/rogue53"
make uninstall PREFIX="$HOME/.local"
```

`PREFIX`（既定：`/usr/local`）、`BINDIR`（既定：`$(PREFIX)/bin`）、`DESTDIR`（パッケージ用の一時配置先）を指定できます。実行ファイル名は `PROG` または `PROGRAM` で変更できます。例：

```sh
make PROG=rogue53-ja install PREFIX="$HOME/.local"
make PROG=rogue53-ja uninstall PREFIX="$HOME/.local"
make install DESTDIR=/tmp/rogue53-package PREFIX=/usr/local
```

アンインストールでは指定した実行ファイルとインストール済みのmanページだけを削除します。セーブファイルとスコアファイルは削除しません。インストール時にもスコアファイルは作成しません。

## 言語の設定

起動時の言語は環境変数 `ROGUEOPTS` で選択できます。

```sh
ROGUEOPTS=language=ja ./src/rogue53
ROGUEOPTS=language=en ./src/rogue53
```

`language=auto` も指定できます。ゲーム中は `o` コマンドのオプション画面で切り替えられます。`name`、`fruit`、`file` などの設定も `ROGUEOPTS` またはオプション画面で変更できます。

## 基本操作

| キー | 動作 |
|---|---|
| `h` `j` `k` `l` | 左・下・上・右へ移動 |
| `?` | コマンド一覧 |
| `/` | 画面上の記号の説明 |
| `i` | 持ちものを見る |
| `o` | オプション設定・言語切替 |
| `S` | セーブして終了 |
| `Q` | ゲームを終了 |

その他の操作は [日本語の案内書](rogue_ja.txt) を参照してください。英語の原典は [案内書](src/rogue.doc) と [manページ](src/rogue.6) を収録しています。

macOS/Linux用の日本語manページの原稿は [`rogue.6.ja.in`](rogue.6.ja.in)、英語版は [`rogue.6.en.in`](rogue.6.en.in) です。`make` または `make man` で各言語のmanページが生成され、`make install` でインストールされます。インストール後は `man rogue53` で参照できます。日本語表示には日本語ロケールを使用してください。

## セーブとスコア

`S` コマンドでセーブし、ゲームを終了します。標準のセーブファイルはホームディレクトリ（Windowsではユーザープロファイル）の `rogue53.save` です。

```sh
./src/rogue53 -r                  # 標準のセーブから再開
./src/rogue53 /path/to/savefile   # 指定したファイルから再開
./src/rogue53 -s                  # スコアを表示
```

セーブファイルは再開に成功すると削除されます。

スコアファイルは実行時の作業ディレクトリに `rogue53.scr` という名前で必要に応じて作成されます。

## 著作権・ライセンス

Rogueの原作者はMichael Toy、Ken Arnold、Glenn Wichmanです。著作権表示と利用・再配布条件は [LICENSE](LICENSE) を参照してください。
