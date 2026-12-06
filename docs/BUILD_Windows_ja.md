# Windowsでのビルド — Rogue 5.3 JEC

Rogue 5.3 JECをWindows 10／11（64ビット）向けにビルドする手順です。**Windows Terminal**を推奨します。MSYS2 UCRT64とPDCursesModのVTバックエンドを使用し、WinConバックエンドは使用しません。

## 準備

[MSYS2](https://www.msys2.org/)をインストールし、**MSYS2 UCRT64**を開いて更新します。

```sh
pacman -Syu
```

更新が必要な場合は案内に従ってシェルを開き直してください。次にビルドツールをインストールします。

```sh
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-pdcurses
```

## ビルド

ソースを展開したフォルダで実行します。

```sh
make
```

`src/rogue53.exe` が作成されます。`src`内から実行する場合も `make` を使用できます。ゲームの日本語・英語は実行中の `o` コマンドまたは `ROGUEOPTS` で切り替えられます。

実行ファイル名を変更する例：

```sh
make PROGRAM=rogue53-custom
```

実行名やコンパイル時設定を変更した際は `make -C src clean` を実行するか、別の `BUILD_DIR` を指定してください。`PROGRAM=` と `PROG=` はどちらも使用できます。

ウィザード機能付きの個人用ビルドは `make wizard` で作成できます。ウィザード版は一般配布用ZIPには含まれません。

## 配布ZIP

```sh
make dist.win
```

`src/rogue53_006_windows.zip` を作成します。ZIPには通常版の `rogue53.exe`、Windows向けの日本語・英語README、案内書、ライセンスが入ります。`make -C src dist.win PROGRAM=rogue53-custom` のように実行名を変更できます。

## 起動と保存先

Windows TerminalのPowerShellでは、実行ファイル名の前に `.\` を付けます。

```powershell
.\rogue53.exe
$env:ROGUEOPTS = 'language=ja'
.\rogue53.exe -s
```

既定のセーブファイルはWindowsのユーザープロファイルにある `rogue53.save`、スコアは現在の作業ディレクトリの `rogue53.scr` です。`S` で保存し、`-r` で再開します。再開成功後はセーブファイルが消費されます。

`ROGUEOPTS` の設定例はWindows同梱の `README_ja.txt` に記載しています。

## Windows配布時の注意

通常版とウィザード版は別のオブジェクト領域を使用します。アイコンはWindows実行ファイルに埋め込まれます。PDCursesModは静的にリンクします。
