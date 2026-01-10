# DOOM WebAssembly

ブラウザで動作する DOOM の WebAssembly 実装です。[doomgeneric](https://github.com/ozkl/doomgeneric) をベースに、Emscripten を使用して Web 向けにビルドしています。

![DOOM WebAssembly](https://img.shields.io/badge/DOOM-WebAssembly-red)
![GitHub Pages](https://img.shields.io/badge/GitHub-Pages-blue)

## 特徴

- **ブラウザで動作**: Chrome、Firefox、Safari、Edge で動作確認済み
- **モバイル対応**: スマートフォン/タブレットでも仮想コントローラーで操作可能
- **FreeDoom 同梱**: 追加のファイル無しで即起動可能
- **WAD 差し替え可能**: お手持ちの WAD ファイルを読み込んでプレイ可能
- **単スレッド動作**: SharedArrayBuffer/pthreads 不要（GitHub Pages で動作）
- **ピクセルパーフェクト**: 320×200 の解像度を整数倍率で拡大表示

## デモ

GitHub Pages: https://halc8312.github.io/Pageg_DOOM/

## 操作方法

### PC（キーボード）

| キー | アクション |
|------|------------|
| ↑ / W | 前進 |
| ↓ / S | 後退 |
| ← / A | 左旋回 |
| → / D | 右旋回 |
| Ctrl | 発砲 |
| Space / E | 使用（ドアを開けるなど） |
| Shift | ダッシュ |
| Alt | 横移動モード（Strafe） |
| Tab | マップ表示 |
| Escape | メニュー |
| 1-7 | 武器切り替え |
| F1-F12 | 各種機能 |

### モバイル（タッチ）

- **左側**: 仮想ジョイスティック（移動/旋回）
- **右側ボタン**:
  - **FIRE**: 発砲
  - **USE**: 使用
  - **RUN**: ダッシュ（押しながら移動）
  - **STRAFE**: 横移動モード

※ マルチタッチ対応：移動しながら発砲できます

## ローカルでのビルド・実行

### 前提条件

- [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html)

### セットアップ

```bash
# Emscripten SDK のインストール（初回のみ）
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install latest
./emsdk activate latest

# 環境変数の設定（ターミナルを開くたびに実行）
source ./emsdk_env.sh
```

### ビルド

```bash
# リポジトリをクローン
git clone https://github.com/halc8312/Pageg_DOOM.git
cd Pageg_DOOM

# ビルド実行
./scripts/build.sh
```

ビルドが成功すると、`docs/` ディレクトリに以下のファイルが生成されます:
- `index.html`
- `app.js`
- `style.css`
- `doom.js`
- `doom.wasm`
- `doom.data`

### ローカルでテスト

```bash
# 簡易HTTPサーバーで配信
cd docs
python3 -m http.server 8080
```

ブラウザで http://localhost:8080 を開いてください。

## GitHub Pages へのデプロイ

### 自動デプロイ（推奨）

1. このリポジトリをフォーク
2. Settings → Pages で Source を "GitHub Actions" に設定
3. `main` ブランチに push すると自動でビルド・デプロイされます

### 手動デプロイ

1. ローカルでビルド: `./scripts/build.sh`
2. `docs/` ディレクトリの内容をコミット
3. Settings → Pages で Source を "Deploy from a branch" → `main` → `/docs` に設定

## カスタム WAD の使用

1. ゲームを起動
2. メニューまたはスタート画面で "Load WAD" ボタンをクリック
3. お手持ちの `.wad` ファイルを選択
4. "Restart" ボタンでゲームを再起動

**注意**: DOOM 1/2 の正規 WAD ファイル、または FreeDoom などのフリー WAD が必要です。

## ファイル構成

```
Pageg_DOOM/
├── src/                          # プラットフォーム層ソースコード
│   ├── doomgeneric_web.c         # DOOM プラットフォーム実装
│   ├── web_input_queue.c/.h      # 入力キュー
│   └── web_platform.h            # 共通定数
├── web/                          # Web フロントエンド
│   ├── index.html                # HTMLテンプレート
│   ├── app.js                    # アプリケーションロジック
│   └── style.css                 # スタイルシート
├── third_party/
│   └── doomgeneric/              # doomgeneric エンジン
├── assets/
│   └── freedoom/
│       └── iwad.wad              # FreeDoom WAD（ビルド時に配置）
├── docs/                         # ビルド成果物（GitHub Pages公開用）
├── scripts/
│   ├── build.sh                  # ビルドスクリプト
│   └── clean.sh                  # クリーンスクリプト
└── .github/workflows/
    └── build-deploy.yml          # GitHub Actions ワークフロー
```

## トラブルシューティング

### WASM ファイルが 404 になる

- `docs/` ディレクトリに `doom.wasm` が存在するか確認
- GitHub Pages のサブパス設定を確認（`Module.locateFile` で解決しています）

### ゲームが起動しない

- ブラウザのコンソール (F12) でエラーを確認
- 最新のブラウザを使用しているか確認
- ポップアップブロッカーが干渉していないか確認

### モバイルで操作できない

- 画面をタップして "Start Game" ボタンを押してください
- タッチイベントが正しく動作するよう、HTTPS でアクセスしてください

### WAD ファイルが読み込めない

- ファイル拡張子が `.wad` か確認
- 正しい IWAD ファイル（DOOM.WAD, DOOM2.WAD, freedoom1.wad など）を使用しているか確認

## ライセンス

このプロジェクトは複数のコンポーネントで構成されています:

- **doomgeneric**: [MIT License](https://github.com/ozkl/doomgeneric/blob/master/LICENSE)
- **DOOM ソースコード**: [GNU GPL v2](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html)
- **FreeDoom**: [BSD 3-Clause License](https://github.com/freedoom/freedoom/blob/master/COPYING.adoc)
- **このプロジェクト独自のコード**: MIT License

### FreeDoom について

このプロジェクトには [FreeDoom](https://freedoom.github.io/) の WAD ファイルが同梱されています。
FreeDoom は DOOM の完全な代替ゲームコンテンツであり、オリジナルの DOOM WAD ファイルとは異なります。
オリジナルの DOOM をプレイしたい場合は、正規のコピーを購入してください。

## 技術詳細

### アーキテクチャ

```
┌─────────────────────────────────────────────────────────┐
│                     Web Browser                          │
├─────────────────────────────────────────────────────────┤
│  app.js (JavaScript)                                     │
│  ├─ Canvas2D レンダリング                                │
│  ├─ キーボード/タッチ入力処理                            │
│  └─ WAD ファイル管理                                     │
├─────────────────────────────────────────────────────────┤
│  doom.wasm (WebAssembly)                                │
│  ├─ doomgeneric エンジン                                 │
│  └─ doomgeneric_web.c (プラットフォーム層)              │
├─────────────────────────────────────────────────────────┤
│  Emscripten Virtual File System                         │
│  └─ /wad/iwad.wad                                       │
└─────────────────────────────────────────────────────────┘
```

### 画面描画フロー

1. DOOM エンジンが `DG_ScreenBuffer` (320×200, 32bit BGRA) にレンダリング
2. JavaScript が `web_get_screen_buffer_ptr()` でバッファポインタを取得
3. `Module.HEAPU8` から ImageData にコピー（BGRA → RGBA 変換）
4. `ctx.putImageData()` で Canvas に描画
5. CSS `image-rendering: pixelated` で拡大表示

### 入力処理フロー

1. JavaScript がキーボード/タッチイベントを受信
2. DOOM キーコードに変換
3. `web_push_key_event()` でリングバッファに追加
4. DOOM エンジンが `DG_GetKey()` でイベントを取得・処理

## 謝辞

- [ozkl/doomgeneric](https://github.com/ozkl/doomgeneric) - ポータブル DOOM 実装
- [id Software](https://www.idsoftware.com/) - オリジナル DOOM
- [FreeDoom](https://freedoom.github.io/) - フリーゲームコンテンツ
- [Emscripten](https://emscripten.org/) - WebAssembly コンパイラ