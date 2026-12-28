デジタル放送汎用視聴プログラム実装研究資料
==========================================
デジタル放送汎用視聴プログラム実装研究資料(略称 TVTest)は、パーソナルコンピュータ上において、デジタル放送の視聴を行うプログラムの実装を研究する目的で頒布される研究資料です。

この資料は MPEG-2 TS を扱うための基本的な機能を実装しています。  
CAS 処理は実装されていないため、一般のテレビ放送を視聴することはできません。


依存ライブラリ
--------------
* [DirectShow BaseClasses](https://github.com/Microsoft/Windows-classic-samples/tree/master/Samples/Win7Samples/multimedia/directshow/baseclasses)
* [Fraunhofer FDK AAC](https://github.com/mstorsjo/fdk-aac)
* [FAAD2](https://github.com/knik0/faad2)
* [libmad](http://www.underbit.com/products/mad/)
* [liba52](http://liba52.sourceforge.net/)
* [libjpeg](http://www.ijg.org/)
* [libpng](http://libpng.org/)
* [zlib](http://zlib.net/)


ライセンス
----------
GNU General Public License v2.0 or later (GPL-2.0-or-later)


EDCB録画連携 (edcb-recording ブランチ)
--------------------------------------
録画をEDCB (EpgTimerSrv) へ委譲し、チューナー管理と録画実行を
バックグラウンドのEDCB側で行う改造です。手動録画・予約録画・
プラグインAPI経由・コマンドライン録画の全経路が対象です。
手動録画は現在の番組終了まで、終了時刻不明の場合は既定長さで
EDCBへ予約を渡します。さかのぼり録画 (タイムシフト) は内蔵のままです。

設定はiniファイルの録画設定セクション (設定UIは未追加):

* RecordBackend=edcb (既定) / internal (従来の内蔵録画)
* EdcbHost=127.0.0.1
* EdcbPort=4510
* EdcbTimeoutMs=15000
* EdcbFallbackInternal=0 (1でEDCBへ渡せない場合に内蔵録画へ切替)
* EdcbDefaultDurationMinutes=60

EDCB側でネットワーク接続の許可とアクセス制御の許可が必要です。
EDCBへ渡せない場合はエラーを表示し、勝手に内蔵録画へは切り替えません
(EdcbFallbackInternal=1 の場合を除く)。

視聴と録画で同じ物理チューナーを共有する場合
----------------------------------------------
TVTestがドライバを掴んだままだと、EDCBが同じチューナーを開けず
録画に失敗します。構成に応じて EdcbTunerSharing を設定してください。

* exclusive: 同じ物理チューナーを排他的に共有。
  EDCB録画開始の EdcbReleaseLeadSeconds (既定60) 秒前にTVTest側で
  ドライバを解放し、録画終了の EdcbReopenDelaySeconds (既定30) 秒後に
  再オープンして元のチャンネルに戻ります (EdcbReopenAfterRecord=0 で無効)。
  放送中の手動録画では、予約を渡す前に即時解放します。
  対象はこのTVTestから渡した予約のみです。EDCB側で直接入れた予約では
  解放されないため、その場合は視聴を止めるか下記の構成にしてください。
* shared (既定): BonDriverProxy / Mirakurun 等の共有ドライバ経由で、
  同じチャンネルを視聴と録画で共有できる構成。解放はしません。
  チャンネルが異なる場合は共有ドライバ側のチューナー割当が前提です。
* separate: 視聴用と録画用で物理チューナーが別。解放はしません。

推奨形:
1. 視聴用チューナーを1台、EDCB側で録画対象から外す (優先度を下げる /
   録画に使わない設定にする) 構成が最も安定します。この場合は separate。
2. チューナーが足りない場合は共有ドライバ経由 (shared)。
3. 1台しかない場合は exclusive。録画優先で視聴を譲る形になります。

競合でEDCBがチューナーを開けなかった場合は、予約失敗として
エラーを表示します (内蔵録画へは勝手に切り替えません)。

推奨構成: 物理BonDriverはEDCB側の1箇所だけ
------------------------------------------
物理チューナーのBonDriverはEDCB側にだけ置き、TVTestは物理ドライバを
直接開かず、ネットワーク系クライアントBonDriver経由で視聴します。
チューナーの割り当て・競合調整はEDCB／共有サーバー側に任せます。

TVTest側では、物理BonDriverの直接選択・オープンを既定で拒否します。
許可されるのはファイル名に次の文字列を含むクライアント系のみです
(iniの AllowedBonDriverPatterns で変更可):
Proxy, Mirakurun, TCP, UDP, Pipe, Spinel, Network, Remote
物理ドライバを直接使う場合は ini で AllowPhysicalBonDriver=1 を
明示してください (逃げ道)。

使えるクライアント方式 (公開情報で確認できるもの):
* BonDriver_Proxy: BonDriverProxyExサーバー側に物理BonDriverを置き、
  クライアント側はBonDriver_Proxy.dllを配置してLAN内で共有する方式。
  EDCB側も同じくBonDriver_Proxy経由にすれば、物理ドライバは
  サーバー側の1箇所だけになります。
  参考: https://zenn.dev/stuayu/articles/d37211d5df06da
* BonDriver_Mirakurun: Mirakurun (チューナーサーバー) へHTTPで接続する
  クライアント。物理チューナーはMirakurun側で一元管理されます。
  参考: https://qiita.com/m10i/items/28dddff08d5a52dedffb
* BonDriver_TCP / BonDriver_UDP / BonDriver_Pipe: ネットワーク／
  名前付きパイプ経由でTSを受ける方式。送信側の構成が別途必要です。

この一元化構成では、前項の「録画開始前にTVTestがドライバを解放して
譲る」対策 (exclusive) は不要です。既定は shared で解放しません。
exclusive は、やむを得ず同じ物理チューナーを直接共有する場合の
逃げ道として残しています。録画予約をEDCBへ渡す仕組み自体は
構成によらずそのまま使います。

範囲外: クライアントBonDriver自体の新規実装はしません。
既存の公開クライアントBonDriver (上記) を使う前提です。

チューナーが1台だけの場合のポップアップ
----------------------------------------
録画はEDCBへ渡し、視聴はクライアントBonDriver経由という構成で、
物理チューナーが1台しかない場合、録画中は他のチャンネルを
視聴できません。そのとき次のポップアップを出します。

「録画予約のためチャンネルが変更されました。」
(録画中の局名・番組名と録画終了時刻を添えます)

出る場面:
* 録画開始でチューナーが録画チャンネルへ切り替わる／解放される時
* 録画中に他のチャンネルへ変えようとした時
  (この場合チャンネル変更は拒否され、元のチャンネルのままです。
  同じ放送波内のサービス変更は可能です)
* クライアントBonDriver側で選局が失敗し、既知の録画予約と
  競合していると判定できる時

連発防止のため、同じ予約では1回だけ、全体でも
EdcbPopupCooldownSeconds (既定300秒) の間隔を空けます。

設定 (iniの録画設定セクション):
* EdcbTunerCount=1 (既定。チューナーが複数ある場合は台数を設定)
* EdcbSingleTunerPopup=1 (0でポップアップと選局拒否を無効化)
* EdcbPopupCooldownSeconds=300
EdcbTunerSharing=separate (視聴用チューナーを録画に使わない構成)
では出しません。

検出できない場合:
* EDCB側で直接入れた予約など、このTVTestが渡していない予約は
  TVTest側で把握できないため、ポップアップは出ません。
  その場合はクライアントBonDriver側の選局失敗として現れます。
* チャンネル情報に放送波のIDが無い場合、同じチャンネルか
  判定できず、録画中は選局を拒否することがあります。

クラッシュ時のIssue誘導
------------------------
未処理例外のダイアログ (既存の仕組み) に「Issueを開く」ボタンを
追加しました。押すと、フォーク
https://github.com/toromame8373/TVTest のIssue作成ページが
ブラウザで開き、タイトルと本文の雛形が入ります。
自動送信はしません。送信するかどうかは利用者が決めます。

本文に入るのは、例外コード・例外名、TVTestバージョン、
プラットフォーム (x86/x64) のみです。ユーザー名、PC名、
IPアドレス、パス、シリアル、カードID、認証情報は含めません。
詳細はexeと同じ場所の .exception.log を参照する案内が入ります。

環境スペックのチェックボックス:
ダイアログに「環境スペック（BonDriver名・CPU・OS・メモリ等）を
Issue本文に含める」チェックボックスがあります。既定はOFF
(チェックなし) です。ONにした時だけ、次の項目が本文に
追加されます。
* 使用中のBonDriver名 (ファイル名のみ。パスは含めません)
* CPU名、OSバージョン、メモリ量
* TVTestバージョン／ブランチ、録画バックエンド設定
  (edcb/internal)、チューナー共有設定の概要
チェック状態はiniの CrashIssueIncludeEnvironment に保存され、
次回も引き継がれます。

設定 (iniの録画設定セクション):
* CrashIssuePrompt=1 (0でIssueボタンのない従来ダイアログ)
* CrashIssueIncludeEnvironment=0 (既定OFF)

エラーダイアログの段階表示
----------------------------
「チューナーが開けませんでした」だけでは、ドライバが悪いのか
どこで開けなかったのか分からないため、主要なエラー経路の
ダイアログを次の形にしました。

例:
  チューナーを開くことに失敗しました。

  段階: チューナーオープン失敗（OpenTuner）
  対象: BonDriver_Proxy.dll
  エラーコード: BonDriverSourceFilter:4
  詳細: チューナを開けません。BonDriver にチューナを開くよう
        要求しましたがエラーが返されました。

  次に確認すること: 他のアプリがチューナーを掴んでいないか、
  共有サーバー（EDCB側）が起動しているか確認してください。

改良した経路:
* チューナーを開くこと（ドライバファイルが見つからない／
  DLL読み込み失敗／BonDriver作成失敗／チューナーオープン失敗／
  既に開かれている、をエラーコードから判別）
* 物理BonDriver直接使用の禁止（対象はファイル名のみ）
* 選局すること（選局失敗／前回処理中／チューナー未オープン。
  1チューナー録画競合のポップアップが出る場合はそちらを優先）
* EDCBへ録画予約を渡すこと（名前解決失敗／接続拒否／
  接続タイムアウト／送信失敗／応答なし／応答形式不正／
  EDCBが受け付けなかった。対象は接続先ホスト:ポート、
  エラーコードはWSAエラーまたは応答パラメータ）
* 内蔵録画の開始／ファイル切り替え（判別できない場合は
  「段階不明」と表示し、原因を断定しません）

対象のBonDriver名はファイル名のみで、パスは出しません。
詳細文にパスが含まれていてもファイル名に置き換えます。
ユーザー名・PC名・シリアル・カードID・認証情報は含めません。
クラッシュ時のIssue誘導とは別経路で、環境スペックの
チェックボックス既定OFFは変わりません。

判別できない範囲:
* BonDriver内部でなぜOpenTuner/SetChannelが失敗したかまでは
  分かりません（ドライバが返すのは成否のみのため）。
  その場合は段階と「次に確認すること」までを表示します。
* エラーコードが分類表にない場合は「段階不明」です。
