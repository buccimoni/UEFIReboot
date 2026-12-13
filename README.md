# UEFI Reboot

バージョン: **0.0.2**

Windows から UEFI ファームウェア設定画面へ再起動する小型ユーティリティです。明るいブルー基調のカード型 UI と、大きな再起動ボタンを採用しています。

## ビルド環境

- Visual Studio 2026
- 「C++ によるデスクトップ開発」ワークロード
- Windows SDK
- x64

.NET Runtime / .NET SDK / VC++ Runtime の追加インストールは不要です。
Windows 標準 API と `shutdown.exe` のみを使用します。

## ビルド方法

1. `UEFIReboot.vcxproj` を Visual Studio 2026 で開きます。
2. 構成を `Release`、プラットフォームを `x64` にします。
3. 「ビルド」→「ソリューションのビルド」（または Ctrl+Shift+B）を実行します。

生成物:

```text
Release\UEFIReboot.exe
```

アプリケーションアイコンは `UEFIReboot.ico` をリソースとして EXE に埋め込んでいます。
EXE と ICO を別々に配布する必要はありません。

## 使い方

1. `UEFIReboot.exe` を起動します。
2. 「再起動して UEFI に入る」をクリックします。
3. 確認ダイアログで OK を選択します。
4. UAC の確認で許可すると Windows が再起動し、UEFI 設定画面への移動を要求します。

アプリ自体の起動に管理者権限は不要です。再起動処理の実行時だけ UAC を表示します。
確認ダイアログまたは UAC をキャンセルした場合、再起動は開始されません。

## 動作の仕組み

Windows 標準のコマンドを実行します。

```cmd
shutdown.exe /r /fw /t 0
```

- `/r`: 再起動
- `/fw`: 次回起動時にファームウェア設定画面を開くよう要求
- `/t 0`: 待ち時間なし

## 注意事項

- Windows が UEFI モードで起動している必要があります。`msinfo32` の「BIOS モード」で確認できます。
- PC の UEFI ファームウェアが Windows からの設定画面起動要求に対応している必要があります。
- 実行すると即時再起動するため、必ず作業中のデータを保存してください。
- BitLocker / デバイス暗号化を利用している場合、TPM、Secure Boot、起動方式などの変更によって回復キーを求められることがあります。UEFI 設定を変更する前に回復キーを確認・保管してください。
- ファームウェア設定の変更は、内容を理解したうえで慎重に行ってください。

## ファイル構成

- `UEFIReboot.vcxproj`: Visual Studio C++ プロジェクト
- `UEFIReboot.cpp`: アプリケーション本体
- `UEFIReboot.rc`: アイコンリソース定義
- `resource.h`: リソース ID
- `UEFIReboot.ico`: アプリケーションアイコン
- `UEFIReboot.png`: アプリ内ロゴ画像
- `README.md`: この説明書

## アイコン画像について

アプリ内ロゴは `UEFIReboot.png` を RCDATA リソースとして実行ファイルに埋め込み、GDI+ で描画します。実行時に外部 PNG ファイルは必要ありません。タイトルバーなどの Windows アイコンには `UEFIReboot.ico` を使用します。
