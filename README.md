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
