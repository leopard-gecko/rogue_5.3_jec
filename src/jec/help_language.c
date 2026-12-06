/* Rogue 5.3's exact help command order; 5.4.5 JEC Japanese wording.
 * Preserve original English pointers and h_print flags, including F/m/!.
 * This module changes display names only. */
#include <curses.h>
#include "../rogue.h"
#include "language.h"

void jrogue_apply_help_language(void)
{
    static const char *original[63];
    static const char *japanese[] = {
    "\tヘルプを表示する",
    "\t画面の文字が表すものを表示",
    "\t左に進む",
    "\t下に進む",
    "\t上に進む",
    "\t右に進む",
    "\t左上に進む",
    "\t右上に進む",
    "\t左下に進む",
    "\t右下に進む",
    "\t左に走る",
    "\t下に走る",
    "\t上に走る",
    "\t右に走る",
    "\t左上に走る",
    "\t右上に走る",
    "\t左下に走る",
    "\t右下に走る",
    "\t何かを見つけるまで左に進む",
    "\t何かを見つけるまで下に進む",
    "\t何かを見つけるまで上に進む",
    "\t何かを見つけるまで右に進む",
    "\t何かを見つけるまで左上に進む",
    "\t何かを見つけるまで右上に進む",
    "\t何かを見つけるまで左下に進む",
    "\t何かを見つけるまで右下に進む",
    "\t<SHIFT><方角>: 走る",
    "\t<CTRL><方角>: 何かを見つけるまで走る",
    "<方角>\tやられそうになるまで戦う",
    "<方角>\tどちらかが倒れるまで戦う",
    "<方角>\t物を投げる",
    "<方角>\t落ちているものの上に乗る",
    "<方角>\tつえを振りかざす",
    "<方角>\tわなの種類を調べる",
    "\tわなと隠しとびらを探す",
    "\t階段を降りる",
    "\t階段を登る",
    "\tその場で休む",
    "\t持ちものを見る",
    "\t１つの持ちものを見る",
    "\t水薬を飲む",
    "\t巻き物を読む",
    "\t食べ物を食べる",
    "\t武器を手に持つ",
    "\tよろいを着る",
    "\tよろいを脱ぐ",
    "\t指輪をはめる",
    "\t指輪をはずす",
    "\t持ちものを落とす",
    "\t持ちものに呼び名をつける",
    "\t現在の武器を見る",
    "\t現在のよろいを見る",
    "\t現在の指輪を見る",
    "\t現在のステータスを表示",
    "\t今まで何を発見したかを表示",
    "\tオプションの表示・設定",
    "\t画面を描き直す",
    "\t最後のメッセージを再表示する",
    "\tコマンドを中止する",
    "\tシェルに抜ける",
    "\tゲームをセーブして終了する",
    "\tゲームを終了する",
    "\tバージョン情報を表示する"
    };
    static int initialized = 0;
    size_t i;
    if (!initialized) {
        for (i=0; i<sizeof(japanese)/sizeof(japanese[0]); ++i)
            original[i] = Helpstr[i].h_desc;
        initialized = 1;
    }
    for (i=0; i<sizeof(japanese)/sizeof(japanese[0]); ++i)
        Helpstr[i].h_desc = jrogue_lang_is_japanese ? (char *)japanese[i] : (char *)original[i];
}
