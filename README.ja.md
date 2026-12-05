[English](README.md)

# 4D for MySQL

旧 **4D for MySQL** プラグイン（2003/2004 年）を置き換える、新しいネイティブプラグインです。コマンド名、引数の順序と型、接続 ID とセレクト ID の仕組み、0 から始まるフィールド番号は元のまま残しています。[MariaDB Connector/C](https://github.com/mariadb-corporation/mariadb-connector-c) を使い、現行の MySQL と MariaDB サーバーに接続します。

- 全体を Unicode で処理します（4D との境界は UTF-16、通信は `utf8mb4`）。
- 値はサーバー側のプリペアドステートメントで渡します。SQL 文字列に値を埋め込むことはありません。
- ピクチャは 1 つの通常の画像ファイル（PNG、PDF、SVG、TIFF、BMP、JPEG、GIF のいずれか）として保存します。4D 独自のコンテナ形式は使いません。
- コマンドは追加していません。2004 年版リファレンスガイドの 28 コマンドをすべて実装しています。

> **状態：リリース前です。** コア部分はネイティブテストで MariaDB サーバーに接続して検証済みです。ただし macOS と Windows 向けのビルドも 4D 上での実行もまだ行っておらず、リリースもしていません。何を検証済みかは [docs/validation.md](docs/validation.md) を、MariaDB Connector/C のリンク方式（未決定）については [docs/licensing.md](docs/licensing.md) をご覧ください。

## 動作環境

- 4D 21 以降
- macOS 11 以降（ユニバーサル：arm64 と x86_64）、または Windows 10/11 x64
- TCP で接続できる MySQL または MariaDB サーバー

## コマンド

| Command | Syntax |
|---|---|
| `MySQL_Connect` | `MySQL_Connect(server; database; user; password) → Longint` |
| `MySQL_LastConnectFailure` | `MySQL_LastConnectFailure → Text` |
| `MySQL_Close` | `MySQL_Close(connID)` |
| `MySQL_AddIntegerParameter` | `MySQL_AddIntegerParameter(connID; key; value)` |
| `MySQL_AddLongintParameter` | `MySQL_AddLongintParameter(connID; key; value)` |
| `MySQL_AddRealParameter` | `MySQL_AddRealParameter(connID; key; value)` |
| `MySQL_AddStringParameter` | `MySQL_AddStringParameter(connID; key; value)` |
| `MySQL_AddTextParameter` | `MySQL_AddTextParameter(connID; key; value)` |
| `MySQL_AddDateParameter` | `MySQL_AddDateParameter(connID; key; value)` |
| `MySQL_AddPictureParameter` | `MySQL_AddPictureParameter(connID; key; value)` |
| `MySQL_AddBlobParameter` | `MySQL_AddBlobParameter(connID; key; value)` |
| `MySQL_Select` | `MySQL_Select(connID; sql) → Longint` |
| `MySQL_Execute` | `MySQL_Execute(connID; sql)` |
| `MySQL_ErrorCode` | `MySQL_ErrorCode(connID) → Longint` |
| `MySQL_ErrorString` | `MySQL_ErrorString(connID) → Text` |
| `MySQL_FieldCount` | `MySQL_FieldCount(selectID) → Longint` |
| `MySQL_GetFieldName` | `MySQL_GetFieldName(selectID; fieldIndex) → Text` |
| `MySQL_NextRow` | `MySQL_NextRow(selectID) → Longint` (1 = row, 0 = end) |
| `MySQL_GetStringField` | `MySQL_GetStringField(selectID; fieldIndex) → Text` |
| `MySQL_GetDateField` | `MySQL_GetDateField(selectID; fieldIndex; day; month; year)` |
| `MySQL_GetIntegerField` | `MySQL_GetIntegerField(selectID; fieldIndex) → Longint` |
| `MySQL_GetLongIntField` | `MySQL_GetLongIntField(selectID; fieldIndex) → Longint` |
| `MySQL_GetTextField` | `MySQL_GetTextField(selectID; fieldIndex) → Text` |
| `MySQL_GetRealField` | `MySQL_GetRealField(selectID; fieldIndex) → Real` |
| `MySQL_GetTimeField` | `MySQL_GetTimeField(selectID; fieldIndex; hour; minutes; seconds)` |
| `MySQL_GetPictureField` | `MySQL_GetPictureField(selectID; fieldIndex) → Picture` |
| `MySQL_GetBlobField` | `MySQL_GetBlobField(selectID; fieldIndex) → BLOB` |
| `MySQL_CloseSelect` | `MySQL_CloseSelect(selectID)` |

例：

```4d
var $conn; $sel : Integer
$conn:=MySQL_Connect("db.example.com:3306"; "shop"; "user"; "secret")
If ($conn=0)
	ALERT(MySQL_LastConnectFailure)
Else 
	MySQL_AddTextParameter($conn; "%1"; "O'Reilly")
	$sel:=MySQL_Select($conn; "SELECT id, name FROM customers WHERE name = %1")
	While (MySQL_NextRow($sel)=1)
		// フィールド番号は 0 から
		ALERT(String(MySQL_GetLongIntField($sel; 0))+" "+MySQL_GetTextField($sel; 1))
	End while 
	MySQL_CloseSelect($sel)
	MySQL_Close($conn)
End if 
```

プレースホルダーは引用符で囲まないでください。`name = '%1'` ではなく `name = %1` と書きます。

2004 年版ガイドに定めのない動作（パラメーターの有効期間、SQL NULL、オーバーフロー、タイムゾーン、TLS、ピクチャ形式の選択、エラーコード）は [docs/compatibility-matrix.md](docs/compatibility-matrix.md) にまとめています。主な点は次のとおりです。

- 登録したパラメーターは、同じ接続で次に実行する `MySQL_Select` または `MySQL_Execute` で使われ、そこで消えます。
- SQL NULL を読んだ取得コマンドは空の値を返し、`MySQL_ErrorCode` を −5 にします。
- Integer または Longint の範囲を超える値は 0 を返し、エラー −7 になります。黙って切り捨てることはありません。
- サーバーが TLS に対応していれば TLS を使います（証明書は検証しません）。

## 定数

ありません。

## ビルド

ビルド手順とテスト手順は [README.md](README.md#building-from-source) を参照してください。

## ライセンス

このリポジトリは MIT ライセンスです。MariaDB Connector/C は LGPL-2.1-or-later、zlib は zlib ライセンスです。[THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES) と [docs/licensing.md](docs/licensing.md) を参照してください。
