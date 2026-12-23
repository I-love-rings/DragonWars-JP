# Dragon Wars 日本語化パッチ（非公式）

PC 版「Dragon Wars」（GOG 版）を日本語で表示する非公式パッチと、そのソース・訳・ビルド用のツールです。
メニュー、会話、場所の説明、戦闘の文、アイテムや魔法の名前などを、ドット文字の「東雲ゴシック」で表示します。マニュアルの段落集にあたる文章も、ゲームの画面にそのまま出ます。

- 配布物: [Releases](https://github.com/I-love-rings/DragonWars-JP/releases/latest) の `DragonWars_JP_v*.zip`
- 利用者向けの説明: [docs/README_JP.txt](docs/README_JP.txt)（配布 zip の README）

> **ネタバレ注意**: `text/` フォルダには、最後までの文章の訳がすべて入っています。遊び終えるまでは開かないことをおすすめします。

## 入れ方

1. ゲームを終了する
2. zip を展開し、中の `winmm.dll`・`dwjp_text.txt`・`dwjp_paragraphs.txt` の 3 つを、ゲームの `DOSBOX` フォルダ（`DOSBox.exe` がある場所）に置く
   例: `D:\GOG Galaxy\Games\Dragon Wars\DOSBOX`
3. いつもどおりゲームを起動する

英語版に戻すときは、ゲームを終了してからこの 3 つのファイルを消します。ゲームのファイルは書き換えません。セーブデータは英語版と共通で、どちらで保存したものも、もう一方で続けられます。

## 知っておいてほしいこと

- 動作の対象は、DOSBox 0.74-2.1 が付属する GOG 版です。違う版の DOSBox や `DRAGON.COM` では、何もせずに英語のまま動きます。
- メニューのキーは英語版と同じです。名前や答えを打ちこむ場面では、半角の英字で入力してください。
- 題名の絵と画面右上のロゴ、会社名、著作権の表示、CGA で遊ぶときの絵に描かれた文字の一部、変換ツールの DWTRAN.COM、マニュアルの PDF は英語のままです。
- DOSBox の拡大方式（scaler）を 2xsai や tv2x に変えると、文字のまわりに小さな点や線の途切れが出ることがあります。最初の設定（normal2x）では出ません。
- 設定メニューの「C. Tandy 16色」で遊ぶには、DOSBox の設定も `machine=tandy` にする必要があります（英語版でも同じです）。
- 全部の場面を遊んで確かめたわけではありません。誤訳や表示の崩れは、[Issues](https://github.com/I-love-rings/DragonWars-JP/issues) で教えてください。

## しくみ

| 項目 | 内容 |
|---|---|
| ゲーム | DOS 版の `DRAGON.COM` を、付属の DOSBox 0.74-2.1 で動かしている |
| 読み込み | `DOSBox.exe` が読み込む `winmm.dll` の代理（[src/main.c](src/main.c)）。本物の関数はすべて転送する。DOSBox と `DRAGON.COM` の版を確かめ、違えば何もしない |
| 訳の差し替え | ゲームが文を画面に出すところを、メモリ上で横取りする（[src/text.c](src/text.c)）。英文から計算した番号で `dwjp_text.txt` の訳を引く。名前や数をつないで作る戦闘の文などは、文型に当てはめて日本語の語順に組み直す |
| 文字の表示 | ゲームには 1 文字ずつ目印の模様を描かせ、DOSBox が画面を出す直前に、その場所へ 16×16 ドットの字を描く（[src/draw.c](src/draw.c)）。OpenGL 出力では、画面の実際の画素に合わせて整数倍で描き、線の太さをそろえる（[src/gl.inc](src/gl.inc)） |
| マウスカーソル | 目印の模様が壊れないように、ゲームからは位置だけを受け取り、日本語を描いたあとに重ねる |
| フォント | 東雲ゴシック 16 ドット。DLL に埋め込んである |

**ゲームのプログラムやデータは、このリポジトリにも配布物にも入っていません。** 入っている英語は、訳を当てはめるための短い名前と文型だけです。

## ビルド手順

Windows の Git Bash で、Python 3 と `ziglang` パッケージを使います。

```
python tools/mkfont.py          # fonts/ から build/font.bin
sh src/build.sh                 # build/winmm.dll
python tools/mkdist.py 1.0.0    # dist/ に配布用の zip
```

`sh src/build.sh test` で、キー入力の自動化と画面の保存ができる試験用の DLL（`build/test/winmm.dll`）ができます。
`src/exports.inc` と `src/winmm.def` は、`tools/mkwinmm.py` が Windows の `winmm.dll` から作ったものです（`pefile` を使います）。

訳を直すときは、[text/dwjp_text.txt](text/dwjp_text.txt) と [text/dwjp_paragraphs.txt](text/dwjp_paragraphs.txt) を編集します。書き方はファイルの先頭にあります。訳語と口調の決まりは [text/用語集.md](text/用語集.md) にあります。

## 訳について

訳は Claude（Anthropic の AI）が英語の原文から新しく作り、原文と突き合わせて見直しました。過去に国内で発売された日本語版の訳や素材は使っていません。

## ライセンス

- プログラムと訳文: MIT License（[LICENSE](LICENSE)）
- 東雲フォント（`fonts/shinonome/`）: The Electronic Font Open Laboratory（/efont/）。Public Domain として提供されています（[LICENSE.txt](fonts/shinonome/LICENSE.txt)、作者は [AUTHORS.txt](fonts/shinonome/AUTHORS.txt)）

非公式のパッチです。Interplay や GOG とは関係ありません。不具合をこれらの会社に問い合わせないでください。利用は自己責任でお願いします。
