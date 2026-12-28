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
