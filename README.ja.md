[English](README.md)

# 4D for MySQL

旧 **4D for MySQL** プラグイン（2003/2004 年）を置き換える、新しいネイティブプラグインです。コマンド名、引数の順序と型、接続 ID とセレクト ID の仕組み、0 から始まるフィールド番号は元のまま残しています。[MariaDB Connector/C](https://github.com/mariadb-corporation/mariadb-connector-c) を使い、現行の MySQL と MariaDB サーバーに接続します。

- 全体を Unicode で処理します（4D との境界は UTF-16、通信は `utf8mb4`）。
- 値はサーバー側のプリペアドステートメントで渡します。SQL 文字列に値を埋め込むことはありません。
- ピクチャは 1 つの通常の画像ファイル（PNG、PDF、SVG、TIFF、BMP、JPEG、GIF のいずれか）として保存します。4D 独自のコンテナ形式は使いません。
- コマンドは追加していません。2004 年版リファレンスガイドの 28 コマンドを、ガイドどおりの構文ですべて実装しています。値を取得するコマンドは最後の引数に値を返すので、既存のコードはそのまま動きます。

> **状態：[v0.1.2](https://github.com/miyako/4d-plugin-4D-for-MySQL/releases/tag/v0.1.2) です。**
> リリースパイプラインでビルドし、両プラットフォームで署名と公証を行っています。macOS 版は Developer ID Application 署名（ハードンドランタイム）とステープル済みの公証チケット、Windows 版の `.4DX` は RFC 3161 タイムスタンプ付きの Authenticode 署名を持ちます。macOS（arm64）と Windows（x64）の tool4d 21.0 でデータベースサーバーなしのテストを実行しました。**4D からの実際の MySQL/MariaDB サーバーへの接続はまだテストしていません。** データベース処理は Linux 上で MariaDB 10.11 を相手にネイティブテストで検証済みです。何を検証済みかは [docs/validation.md](docs/validation.md) を、同梱ライブラリのライセンスについては [docs/licensing.md](docs/licensing.md) をご覧ください。

## 動作環境

- 4D 21 以降
- macOS 11 以降（ユニバーサル：arm64 と x86_64）、または Windows 10/11 x64
- TCP で接続できる MySQL または MariaDB サーバー

## インストール

1. [リリースページ](https://github.com/miyako/4d-plugin-4D-for-MySQL/releases/tag/v0.1.2) から `mysql-0.1.2.dmg`（macOS 用、公証・ステープル済み）または `mysql-0.1.2.zip` をダウンロードし、`SHA256SUMS` と照合します。アーカイブ内の Windows 用 `.4DX` は Authenticode 署名済みです（`Get-AuthenticodeSignature` が `Valid` を返します）。
2. `mysql.bundle` を 4D プロジェクトの `Plugins` フォルダー（`Project` フォルダーと同じ階層）にコピーし、4D を再起動します。同じバンドルが macOS と Windows の両方で動作します。

アーカイブには同梱ライブラリのライセンス表示（`THIRD-PARTY-NOTICES/`、`THIRD-PARTY.json`）とビルドの来歴情報も含まれています。

## コマンド

構文は 2004 年版ガイドのとおりです（現在の 4D では String は Text、Integer は Longint です）。

| Command | Syntax |
|---|---|
| `MySQL_Connect` | `MySQL_Connect(server; database; user; password) → Longint` |
| `MySQL_LastConnectFailure` | `MySQL_LastConnectFailure → String` |
| `MySQL_Close` | `MySQL_Close(connID)` |
| `MySQL_AddIntegerParameter` | `MySQL_AddIntegerParameter(connID; key; paramValue)` |
| `MySQL_AddLongintParameter` | `MySQL_AddLongintParameter(connID; key; paramValue)` |
| `MySQL_AddRealParameter` | `MySQL_AddRealParameter(connID; key; paramValue)` |
| `MySQL_AddStringParameter` | `MySQL_AddStringParameter(connID; key; paramValue)` |
| `MySQL_AddTextParameter` | `MySQL_AddTextParameter(connID; key; paramValue)` |
| `MySQL_AddDateParameter` | `MySQL_AddDateParameter(connID; key; paramValue)` |
| `MySQL_AddPictureParameter` | `MySQL_AddPictureParameter(connID; key; paramValue)` |
| `MySQL_AddBlobParameter` | `MySQL_AddBlobParameter(connID; key; paramValue)` |
| `MySQL_Select` | `MySQL_Select(connID; query) → Longint` |
| `MySQL_Execute` | `MySQL_Execute(connID; statement)` |
| `MySQL_ErrorCode` | `MySQL_ErrorCode(connID) → Longint` |
| `MySQL_ErrorString` | `MySQL_ErrorString(connID) → String` |
| `MySQL_FieldCount` | `MySQL_FieldCount(selectID) → Integer` |
| `MySQL_GetFieldName` | `MySQL_GetFieldName(selectID; fieldIndex; fieldName)` |
| `MySQL_NextRow` | `MySQL_NextRow(selectID) → Integer` (1 = row, 0 = end) |
| `MySQL_GetStringField` | `MySQL_GetStringField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetDateField` | `MySQL_GetDateField(selectID; fieldIndex; day; month; year)` |
| `MySQL_GetIntegerField` | `MySQL_GetIntegerField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetLongIntField` | `MySQL_GetLongIntField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetTextField` | `MySQL_GetTextField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetRealField` | `MySQL_GetRealField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetTimeField` | `MySQL_GetTimeField(selectID; fieldIndex; hour; minutes; seconds)` |
| `MySQL_GetPictureField` | `MySQL_GetPictureField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetBlobField` | `MySQL_GetBlobField(selectID; fieldIndex; fieldValue)` |
| `MySQL_CloseSelect` | `MySQL_CloseSelect(selectID)` |

例：

```4d
var $conn; $sel; $id : Integer
var $name : Text
$conn:=MySQL_Connect("db.example.com:3306"; "shop"; "user"; "secret")
If ($conn=0)
	ALERT(MySQL_LastConnectFailure)
Else 
	MySQL_AddStringParameter($conn; "%1"; "O'Reilly")
	$sel:=MySQL_Select($conn; "SELECT id, name FROM customers WHERE name = %1")
	If ($sel=0)
		ALERT(MySQL_ErrorString($conn))
	Else 
		While (MySQL_NextRow($sel)=1)
			// フィールド番号は 0 から
			MySQL_GetLongIntField($sel; 0; $id)
			MySQL_GetStringField($sel; 1; $name)
		End while 
		MySQL_CloseSelect($sel)
	End if 
	MySQL_Close($conn)
End if 
```

プレースホルダーは引用符で囲まないでください。`name = '%1'` ではなく `name = %1` と書きます。

2004 年版ガイドに定めのない動作（パラメーターの有効期間、SQL NULL、オーバーフロー、タイムゾーン、TLS、ピクチャ形式の選択、エラーコード）は [docs/compatibility-matrix.md](docs/compatibility-matrix.md) にまとめています。主な点は次のとおりです。

- 登録したパラメーターは、同じ接続で次に実行する `MySQL_Select` または `MySQL_Execute` で使われ、そこで消えます。
- SQL NULL を読んだ取得コマンドは出力引数に空の値を入れ、`MySQL_ErrorCode` を −5 にします。
- Integer または Longint の範囲を超える値は 0 を返し、エラー −7 になります。黙って切り捨てることはありません。
- サーバーが TLS に対応していれば TLS を使います（証明書は検証しません）。
- ガイドにある 4.1/5.0 サーバー向けの `OLD_PASSWORD()` の注意書きには従わないでください。現在の認証方式に対応しています。

## 定数

ありません。

## ビルド

MariaDB Connector/C、zlib、macOS では OpenSSL も静的にリンクするので、プラグインは各プラットフォームで 1 つのバイナリにまとまります。Windows の TLS には Schannel を使います。ビルド手順とテスト手順は [README.md](README.md#building-from-source) を参照してください。

## ライセンス

このリポジトリは MIT ライセンスです。プラグインのバイナリには MariaDB Connector/C（LGPL-2.1-or-later）、zlib（Zlib）、macOS では OpenSSL（Apache-2.0）も含まれます。[THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES) と [docs/licensing.md](docs/licensing.md) を参照してください。
