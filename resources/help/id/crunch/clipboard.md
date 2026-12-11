# Salin, potong, dan tempel

<!-- keywords: potong, salin, tempel, papan klip, pindahkan, duplikat, khusus, nilai, rumus, format, transpos, lewati kosong, tambah, kurangi, kalikan, bagi, operasi, digabung, teks, tab, html, halaman web, program lain, Esc, semut berjalan, bingkai, lebar kolom, catatan, komentar, format angka, semua kecuali bingkai, gambar, bitmap, salin sebagai gambar, gambar cetak, sebagai dicetak, tempel tautan, hiperlink, impor teks, teks dibatasi, seret teks, koma, titik koma, csv, pemisah, atur tempel default, tempel default, lebar tetap, salin tempel -->

**Salin** (**{key:Copy}**) menempatkan salinan sel yang dipilih ke papan klip, yaitu tempat penyimpanan sementara di komputer untuk satu hal dalam satu waktu. **Tempel** (**{key:Paste}**) memasukkan isi papan klip ke sel-sel mulai dari sel yang dipilih. **Potong** (**{key:Cut}**) mirip dengan salin, tetapi saat Anda menempel, sel-sel tersebut dipindahkan dan tempat asalnya dikosongkan.

Sebuah bingkai putus-putus yang bergerak menunjukkan sel yang disalin atau dipotong. Tekan **Esc** untuk menghilangkan bingkai itu; sel-sel tersebut kemudian tidak lagi siap untuk ditempel. Sel yang dipotong juga dilepas jika Anda membuat perubahan lain sebelum menempelkannya (mengetik, menyisipkan, atau mengurungkan): potong lagi jika Anda masih ingin memindahkannya.

## Tempel di dalam JeffCrunch

Semuanya ikut: nilai, rumus, format, dan sel gabungan. Rumus tetap merujuk ke tempat yang sama relatif terhadap posisinya. Contoh: salin **=A1*2** dari B1 lalu tempel ke B5, maka rumus itu menjadi **=A5*2**. Bagian yang memakai tanda dolar, seperti **$A$1**, tetap seperti semula. Jika Anda memilih blok yang merupakan kelipatan utuh dari ukuran yang disalin, salinan akan diulang untuk mengisinya: salin satu sel, pilih dua puluh sel, tempel, dan kedua puluh sel akan menerimanya.

Angka yang ditempel dan terlalu lebar untuk kolom yang masih memiliki lebar pertamanya akan melebarkan kolom tersebut.

## Potong memindahkan sel

Saat Anda memotong sel lalu menempelkannya, sel-sel tersebut benar-benar berpindah. Setiap rumus yang merujuk ke sel tersebut akan merujuk ke lokasi barunya. Contoh: B1 berisi **=A1+A2**. Potong A1:A2 lalu tempel di E4, maka B1 menjadi **=E4+E5**. Apa pun yang ada di sel tempat Anda menempel akan hilang (**Urungkan** mengembalikannya), dan rumus yang membaca salah satu sel tersebut akan menampilkan **#REF!**, karena sel yang dibacanya sudah tidak ada. Jika sel yang Anda potong hanya sebagian dari sel gabungan, atau Anda menempel di atas hanya sebagian dari sel gabungan, tidak ada yang dipindahkan: pilih seluruh sel gabungan. Saat Anda memotong sel ke lembar lain, rumus tetap membaca sel yang dibacanya sebelumnya (dengan menyebutkan nama lembarnya). Papan klip dikosongkan setelah potong dan tempel.

## Tempel Khusus

**Ctrl+Alt+V**, atau panah di bawah **Tempel** pada tab **Beranda**, memungkinkan Anda memilih apa yang akan ditempel:

- **Semua**, **Rumus**, **Nilai**, atau **Format**. *Nilai* mengubah rumus menjadi angka atau teks yang ditampilkannya. Sel yang Anda salin dari buku kerja lain ikut membawa tampilannya (font, warna, isian, bingkai, perataan, dan format angka), seperti tampilannya di sana, sehingga tabel yang Anda salin antara dua buku kerja akan tampak sama di keduanya. Sel gabungan dan format bersyarat yang berada di dalam sel yang disalin juga ikut (format bersyarat hanya berlaku untuk sel yang Anda salin, dan menggantikan yang ada pada sel tempat Anda menempel). Format yang membaca lembar lain, atau buku kerja lain, akan dilewati, dan JeffCrunch memberi tahu Anda. Tautan dan catatan pada sel yang disalin ikut dengan **Semua** (tautan yang dimiliki sel tempat Anda menempel akan diganti). Tautan ke lokasi dalam buku kerja tempat Anda menyalin akan dilewati jika buku kerja ini tidak memiliki lembar tersebut, dan JeffCrunch memberi tahu Anda. Menempel **Nilai** atau **Rumus** tidak membawa semua ini.
- **Cocokkan Tema Tujuan**: semuanya, tetapi warna dan font yang berasal dari tema buku kerja (seperti *Aksen 1* atau font isi) mengikuti buku kerja tempat Anda menempel, bukan mempertahankan warna dan font yang tampil di buku kerja tempat Anda menyalin. Contoh: sel berisi isian *Aksen 1*, yang berwarna biru di buku kerja pertama dan hijau di buku kerja kedua, akan menjadi hijau. Jika kedua buku kerja memiliki tema yang sama, tidak ada perbedaannya.
- **Semua Kecuali Bingkai**: semuanya, tetapi sel tetap memakai bingkai yang dimilikinya.
- **Rumus dan Format Angka**, atau **Nilai dan Format Angka**: rumus (atau nilai) ikut bersama cara angkanya ditampilkan, seperti persen atau tanggal, tetapi tidak dengan warna, font, atau bingkai. Sel tetap mempertahankan tampilan yang dimilikinya.
- **Lebar Kolom**: kolom tempat Anda menempel mendapatkan lebar kolom yang disalin.
- **Komentar dan Catatan**: catatan dari sel yang disalin ditempelkan ke sel tempat Anda menempel. Tidak ada nilai sel yang berubah.
- Sebuah **operasi**: **Tambah**, **Kurangi**, **Kalikan**, atau **Bagi**. Angka yang Anda salin digabungkan dengan angka yang sudah ada di sel. Contoh: sel berisi 10 dan 20, Anda menyalin 5, lalu memilih *Kalikan*: sel tersebut menjadi 50 dan 100.
- **Lewati kosong**: sel kosong dalam salinan membiarkan sel tujuannya tetap seperti semula.
- **Transpos**: baris menjadi kolom dan kolom menjadi baris.

## Tombol Opsi Tempel

Tepat setelah Anda menempel sel yang disalin di JeffCrunch, tombol kecil **Opsi Tempel** muncul di dekat sel terakhir yang Anda tempel. Klik tombol itu untuk memilih cara lain dalam memasukkan sel yang sama: **Pertahankan Format Sumber** (semuanya), **Nilai**, **Rumus**, **Format**, **Tanpa Bingkai**, **Cocokkan Tema Tujuan**, **Rumus dan Format Angka**, **Nilai dan Format Angka**, **Pertahankan Lebar Kolom Sumber**, atau **Transpos**. JeffCrunch membatalkan tempelan tersebut dan melakukannya lagi dengan cara itu. Perubahan ini hanya satu langkah: satu kali **Urungkan** membatalkan seluruh tempelan, berapa kali pun Anda mengubah pilihan. Contoh: salin A1:B2, dengan B1 berisi **=A1*2**, lalu tempel di F5. Pilih **Nilai**, dan G5 berisi angka 2, bukan **=F5*2**; pilih **Pertahankan Format Sumber**, dan rumusnya kembali.

Dari keyboard, tekan tombol **Ctrl** (tombol **Control** di Mac) setelah menempel untuk membuka menu tombol ini, lalu gunakan tombol panah dan **Enter** untuk memilih. Tombol ini hilang saat Anda mengubah sel atau apa pun lain dalam buku kerja, menyalin sesuatu yang lain, menekan **Esc**, atau menggulir sel terakhir yang ditempel keluar dari layar (tombol akan muncul lagi saat Anda menggulir kembali). Tombol ini tidak ditawarkan setelah potong dan tempel, atau untuk teks dari program lain.

## Tempel Tautan, Tempel sebagai Hiperlink, dan Tempel Impor Teks

Tiga pilihan lain ada di panah di bawah **Tempel**. Pilihan ini bekerja pada sel yang Anda salin di buku kerja yang sama, kecuali yang terakhir.

- **Tempel Tautan** menempatkan rumus di setiap sel yang merujuk ke sel yang Anda salin. Contoh: salin A1:B2, pilih D4, lalu gunakan **Tempel Tautan**: D4 menjadi **=Sheet1!$A$1**. Saat A1 berubah, D4 ikut berubah. Sel yang disalin dan kosong akan menampilkan 0.
- **Tempel sebagai Hiperlink** menempatkan kata-kata yang sama dengan yang ditampilkan sel yang disalin di setiap sel, dan menjadikan masing-masing sebagai tautan ke sel yang disalin. Tahan **Ctrl** lalu klik salah satunya untuk pergi ke sel tersebut. Fitur ini bekerja pada hingga 2.000 sel sekaligus.
- **Tempel Impor Teks** dipakai untuk teks dari program lain. Fitur ini membuka jendela yang sama dengan saat membuka berkas teks: Anda menentukan apa yang memisahkan bagian-bagiannya (koma, tab, spasi, titik koma, garis tegak, atau lainnya), apa yang mengapit suatu bagian dalam tanda kutip, baris pertama yang dipakai, dan cara membaca setiap kolom (apa adanya, sebagai teks, sebagai tanggal, atau dilewati). Beberapa teks menyejajarkan bagian-bagiannya dalam kolom dengan lebar yang sama, dengan spasi di antaranya. Centang **Kolom memiliki lebar tetap**, lalu tentukan di mana setiap kolom dimulai: setiap baris dipotong di tempat-tempat tersebut, dan spasi di sekitar setiap bagian dihilangkan. Pilih *teks* untuk kolom kode seperti 007, agar angka nol tetap ada. Bagian-bagiannya dimasukkan ke sel, mulai dari sel yang dipilih, sebagai satu langkah yang dapat diurungkan.

## Teks dengan koma, titik koma, atau kolom

Saat teks yang Anda tempel dari program lain jelas berbentuk tabel, JeffCrunch membuka jendela yang sama dengan saat membuka berkas teks, sehingga Anda dapat memeriksa cara pemisahannya sebelum apa pun masuk ke sel. Ini hanya terjadi pada **Tempel** biasa (**{key:Paste}**), tidak pernah pada **Tempel Khusus** atau salah satu pilihannya. Ini terjadi jika teks memiliki setidaknya dua baris dan tidak ada tab, dan salah satu dari berikut berlaku: setiap baris memiliki jumlah bagian yang sama, minimal tiga, dipisahkan dengan koma, titik koma, atau garis tegak, dengan isi di setiap kolom (bagian yang berada di dalam tanda kutip boleh berisi koma); atau bagian-bagiannya sejajar dalam kolom dengan lebar yang sama, dengan celah spasi yang sama di setiap baris (minimal tiga baris, dan minimal dua celah). Angka dengan pemisah ribuan, seperti 1,234, serta baris kode atau daftar yang berakhir dengan koma atau titik koma, tidak dianggap sebagai tabel. Jendela dimulai dengan cara teks tersebut terdeteksi terpisah. Jika angka memakai koma dan bagian-bagiannya dipisahkan titik koma, maka koma adalah tanda desimal. Klik **OK** untuk memasukkan bagian-bagiannya, atau **Batal** untuk tidak memasukkan apa pun.

Contoh: salin baris-baris berikut dari sebuah email.

    nama,jml,harga
    Apel,12,1.50
    Pir,3,0.25

Tempel dengan kolom ketiga, misalnya harga, dan jendela menampilkan tiga kolom, dengan **Koma** tercentang. Satu kalimat dalam satu baris, atau baris yang memiliki jumlah koma berbeda, atau hanya dua bagian per baris, ditempel sebagai kata tanpa jendela. Teks dengan tab langsung masuk ke sel, seperti biasa. Untuk membuka jendela untuk teks apa pun, pilih **Tempel Impor Teks** (di atas).

Hal yang sama terjadi saat Anda menyeret teks dari program lain dan melepaskannya di kisi: teks masuk mulai dari sel yang dipilih. Pelepasan di tempat lain pada jendela tidak melakukan apa-apa.

## Atur Tempel Default

**Atur Tempel Default** adalah pilihan terakhir di panah di bawah **Tempel**. Pilihan ini menentukan apa yang dimasukkan tombol **Tempel** dan **{key:Paste}** saat Anda menyalin sel: semuanya (pada awalnya), atau hanya nilai, hanya rumus, hanya format, dan seterusnya. Contoh: pilih *Nilai*, dan rumus yang disalin akan masuk sebagai angka yang ditampilkannya. Pilihan ini disimpan untuk penggunaan berikutnya. Pilihan ini tidak mengubah **Tempel Khusus** atau pilihan di menu, dan teks dari program lain ditempel apa adanya. Pilih *Semua* untuk kembali ke awal.

Pilihan yang sama juga ada di halaman **Pengeditan** pada **Opsi**, dalam dua kotak: satu untuk sel yang Anda salin di buku kerja ini, dan satu untuk sel yang Anda salin di buku kerja lain. Sampai Anda memilih untuk buku kerja lain, pilihannya mengikuti yang pertama.

## Menu Tempel dan gambar

Panah di bawah **Tempel** mencantumkan pilihan yang biasa, dan juga **Tanpa Bingkai**, **Cocokkan Tema Tujuan**, **Rumus dan Format Angka**, **Nilai dan Format Angka**, **Pertahankan Lebar Kolom Sumber**, dan **Komentar dan Catatan**. Pilihan-pilihan ini sama dengan pilihan di Tempel Khusus, masing-masing cukup satu klik.

Panah di sebelah **Salin** memiliki **Salin sebagai Gambar** dan **Salin sebagai Bitmap**. Masing-masing menempatkan gambar sel yang dipilih di papan klip, digambar seperti yang Anda lihat, dengan garis kisi. Bitmap berukuran sebesar layar. Gambar memiliki titik dua kali lebih banyak, sehingga tetap tajam saat diperbesar. **Salin sebagai Gambar Cetak** menggambar sel seperti yang akan tampak di kertas: garis kisi hanya ada jika pengaturan halaman mencetaknya. Tempelkan ke JeffWrite atau JeffDeck sebagai gambar. Jika sel tidak muat dalam satu gambar, pilih lebih sedikit sel.

## Antarprogram

Saat Anda menyalin, JeffCrunch juga menempatkan sel di papan klip sebagai teks (sel dipisahkan dengan tab, satu baris per baris) dan sebagai tabel untuk halaman web, sehingga program lain dapat mengambilnya. Saat Anda menempel sesuatu yang bukan berasal dari JeffCrunch, misalnya teks dengan tab, atau tabel dari halaman web atau lembar kerja lain, setiap bagian masuk ke sel sendiri dan dibaca seolah-olah Anda mengetiknya: angka, tanggal, dan rumus yang diawali tanda sama dengan. Menyalin dari buku kerja lain yang terbuka di JeffCrunch membawa nilai, rumus, dan tampilan sel (format angka, font, isian, bingkai, dan perataan). Tempelkan di JeffDeck atau JeffPub, dan sel tersebut masuk sebagai tabel yang mempertahankan font, warna isian, bingkai, dan angka seperti yang tampak (lihat **Tempel sel sebagai tabel** di Bantuan program tersebut).

## Yang tidak dapat ditempel

JeffCrunch memberi tahu Anda dan tidak mengubah apa pun jika tempelan akan menjangkau sebagian dari **rumus array**, di atas baris nama kolom sebuah **tabel**, ke dalam sel terkunci pada **lembar yang dilindungi**, melewati akhir lembar, atau ke lebih dari 100.000 sel. Seluruh **rumus array** dapat dipotong dan dipindahkan (pilih semua selnya); sebagian darinya, tabel data, atau baris nama tabel tidak dapat.

## Panel Papan Klip

Panel Papan Klip menyimpan 24 hal terakhir yang Anda salin atau potong di program jendela ini, sehingga Anda dapat menempel item yang lebih lama tanpa menyalinnya lagi. Klik panah kecil di pojok grup **Papan Klip** pada tab **Beranda** (atau tekan **Alt**, lalu **H**, lalu **FO**) untuk membukanya. Sebuah panel akan muncul di samping halaman.

Setiap item menampilkan pratinjau kecil dan jenis isinya: teks, teks berformat, sel, gambar, bentuk, atau slaid. Yang terbaru ada di paling atas. Klik sebuah item untuk menempelkannya di tempat kursor atau pilihan berada. Penempelan ini seperti tempel biasa: satu langkah **Urungkan** membatalkannya, dan tombol Opsi Tempel muncul seperti biasa.

- **Tempel Semua** menempel setiap item, yang paling lama lebih dulu, sehingga urutannya sama dengan urutan Anda menyalinnya.
- **Hapus** menghapus item yang Anda pilih. **Kosongkan Semua** menghapus semuanya.
- Panel hanya mengumpulkan item saat terbuka. Untuk tetap mengumpulkan setelah Anda menutupnya, centang **Tetap kumpulkan saat panel ini ditutup**. Pilihan ini diingat, dan pengumpulan dimulai saat program dijalankan, sebelum Anda membuka panel.
- Untuk juga mengumpulkan apa yang Anda salin di program lain, centang **Juga kumpulkan yang disalin di program lain**. Hanya teks biasa dan gambar yang disimpan, dan pilihan ini mati kembali setiap kali Anda membuka program. Dengan pilihan ini aktif, salinan dari program lain dibaca sepenuhnya sebelum program ini memutuskan untuk menyimpannya, sehingga salinan yang sangat besar dapat membuat program ini berhenti sebentar dan memakai memori sebesar salinan tersebut. Hanya satu bentuk salinan yang dibaca: teksnya jika ada teks, jika tidak satu gambar. Dengan pilihan ini nonaktif, tidak ada yang disalin di program lain yang dibaca.

Item disimpan hanya di memori program. Tidak ada yang disimpan ke berkas, dan daftar dikosongkan saat Anda menutup jendela terakhir program. Item tetap ada di daftar setelah dokumen asalnya ditutup. Item yang lebih besar dari 8 MB tidak disimpan, dan panel akan memberi tahu Anda saat hal itu terjadi; gambar dihitung 4 byte untuk setiap titik (piksel), sehingga gambar lebih dari sekitar 2 juta piksel terlalu besar. Semua item secara bersama-sama dibatasi 64 MB, dan yang paling lama dihapus lebih dulu. Apa pun yang ditandai sebagai rahasia oleh pengelola kata sandi tidak pernah disimpan.
