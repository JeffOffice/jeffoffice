# Tabel pivot
<!-- keywords: rentang di file lain, buku kerja lain, sumber eksternal, rumus daftar, bidang terhitung, item terhitung, urutan penyelesaian, bidang rumus, halaman filter laporan, tabel pivot, telusuri detail, telusuri ringkasan, sisipkan tabel pivot, buat, pilih, pindahkan tabel pivot, getpivotdata, buat getpivotdata, segarkan, segarkan semua, ubah sumber data, daftar bidang, bidang, baris, kolom, nilai, filter, filter laporan, total keseluruhan, subtotal, tata letak, ringkas, garis besar, tabular, hapus, pengaturan nilai bidang, jumlah, hitung, rata-rata, tampilkan nilai sebagai, persen dari total, selisih, total berjalan, format angka, pengaturan bidang, urutkan, saring, teratas, kelompokkan, batalkan pengelompokan, tanggal, bulan, tahun, perluas, ciutkan, opsi, gaya, baris berpita, baris kosong, ulangi label, segarkan saat berkas dibuka, bagan pivot, pengiris, linimasa, tampilkan detail, telusuri detail, baris di balik nilai -->

Tabel pivot adalah laporan kecil yang dibuat dari daftar yang panjang. Misalnya, daftar memiliki satu baris untuk setiap penjualan; laporan menjumlahkan penjualan itu per wilayah dan per bulan. Anda tidak perlu menulis rumus apa pun. Anda cukup menentukan kolom daftar mana yang diletakkan di samping, mana yang diletakkan di bagian atas, dan mana yang dijumlahkan. Laporan kemudian terisi dengan sendirinya.

## Contoh

Berikut adalah daftar di sel A1 sampai C7. Setiap baris adalah satu penjualan.

| Wilayah | Bulan | Jumlah |
|---|---|---|
| Timur | Jan | 10 |
| Timur | Jan | 5 |
| Timur | Feb | 20 |
| Barat | Jan | 7 |
| Barat | Feb | 3 |
| Barat | Feb | 4 |

Tabel pivot dengan **Wilayah** di samping, **Bulan** di bagian atas, dan jumlah **Jumlah** di tengah terlihat seperti ini.

| Jumlah dari Jumlah | Bulan | | |
|---|---|---|---|
| Wilayah | Jan | Feb | Total Keseluruhan |
| Timur | 15 | 20 | 35 |
| Barat | 7 | 7 | 14 |
| Total Keseluruhan | 22 | 27 | 49 |

Timur pada Januari bernilai 15 karena kedua baris Timur untuk Januari, 10 dan 5, dijumlahkan. Kolom Total Keseluruhan menjumlahkan setiap baris, baris Total Keseluruhan menjumlahkan setiap kolom, dan sel di pojok menjumlahkan semuanya.

Istilah yang dipakai di sini:

- **Bidang** adalah sebuah kolom dari daftar. Wilayah, Bulan, dan Jumlah adalah bidang.
- **Baris**, **Kolom**, dan **Nilai** adalah tiga tempat bidang dapat diletakkan. Bidang di Baris memberi satu baris untuk setiap entri yang berbeda; bidang di Kolom memberi satu kolom untuk setiap entri; bidang di Nilai adalah yang dijumlahkan. Tempat keempat, **Filter**, menampung bidang yang menyaring baris yang tidak Anda pilih.
- **Cache** (cache tabel pivot) adalah salinan daftar Anda yang disimpan tabel pivot di dalam berkas, sehingga dapat menampilkan total tanpa membaca sel. Laporan dihitung dari cache, bukan dari sel, sehingga tidak berubah ketika sel berubah. **Segarkan** menyalin ulang sel ke dalam cache.

## Membuat tabel pivot

1. Klik sebuah sel di dalam daftar, atau pilih sel yang ingin Anda gunakan. Daftar memerlukan satu baris nama di atas datanya.
2. Pilih **Sisipkan**, lalu **Tabel Pivot**.
3. Kotak menampilkan sel tempat data berada. Ubah jika tidak sesuai. Anda juga dapat mengetikkan nama sebuah tabel. Untuk memakai daftar yang ada di berkas lain, pilih **Rentang dalam berkas lain**, pilih berkas dengan **Telusuri**, lalu ketikkan rentangnya, atau nama tabel atau nama yang Anda buat di berkas tersebut, seperti `Sheet1!A1:D100`. JeffCrunch dapat membaca buku kerja (`.xlsx`, `.xlsm`, `.xls`, dan `.ods`) serta berkas `.csv`.
4. Pilih tempat tabel pivot akan diletakkan: **Lembar baru** (bawaan), atau sel di lembar ini atau lembar lain. Pilih tempat yang kosong, karena tabel kosong menempati sekitar delapan belas baris dan tiga kolom.
5. Pilih **OK**. Tabel mulai kosong, dan panel **Bidang Tabel Pivot** terbuka. Centang bidang yang Anda inginkan: bidang berisi angka akan dijumlahkan, dan bidang lain akan menjadi baris. Kemudian pindahkan bidang ke kotak-kotak seperti dijelaskan di bagian berikut.

Ketika data berada di berkas lain, tabel pivot menyimpan salinannya, sehingga tabel tetap berfungsi dan tersimpan tanpa berkas tersebut. Lihat Data di berkas lain di bawah.

Lembar baru adalah satu langkah Urungkan tersendiri, begitu pula tabelnya. Saat Anda menyimpan sebagai .xlsx, tabel ditulis sebagaimana program asalnya menuliskannya, sehingga terbuka di sana sebagai tabel pivot. Salinan yang disimpan sebagai .xls atau .ods menyimpan angka yang ditampilkan tabel di dalam selnya, tetapi bukan tabelnya, dan penyimpanan akan memberi tahu Anda hal itu.

## GETPIVOTDATA: membaca satu angka dari tabel pivot

`GETPIVOTDATA` memberikan angka yang ditampilkan tabel pivot untuk nilai, baris, dan kolom yang Anda sebutkan. Untuk contoh di atas:

`=GETPIVOTDATA("Jumlah dari Jumlah", $E$3, "Wilayah", "Timur", "Bulan", "Jan")` menghasilkan 15.

- Argumen pertama adalah nama nilai, seperti yang ditampilkan tabel (misalnya Jumlah dari Jumlah). Nama bidang yang dijumlahkan (Jumlah) juga dapat dipakai.
- Argumen kedua adalah sel mana pun dari tabel pivot.
- Setelah itu datang pasangan bidang dan salah satu itemnya. Jika Anda hanya menyebut Wilayah dan Timur, Anda mendapat total Timur, yaitu 35. Jika tidak menyebut apa pun, Anda mendapat total keseluruhan, yaitu 49. Bidang yang Anda sebutkan harus berupa bidang pertama di baris, atau bidang pertama di kolom, sesuai urutannya.
- Jika tabel tidak menampilkan angka tersebut, sel menampilkan `#REF!`.

Ketika Anda mengklik nilai tabel pivot saat mengetik rumus, JeffCrunch menuliskan rumus ini untuk Anda, sehingga tetap membaca angka yang benar setelah tabel diatur ulang. Untuk menonaktifkannya, pilih **Opsi** pada tab **Tabel Pivot**, lalu hapus centang kotak tentang GETPIVOTDATA.

## Yang dilakukan JeffCrunch terhadap tabel pivot

Tabel pivot dalam buku kerja ditampilkan sebagaimana disimpan. Jika Anda tidak mengubah apa pun, berkas disimpan dengan tabel pivot persis seperti semula. Ketika Anda menyegarkannya atau mengubahnya, JeffCrunch menghitung ulang laporan, menaruh angka baru di sel, dan menulis tabel pivot kembali agar program yang membuatnya dapat membukanya tanpa keluhan.

JeffCrunch dapat menghitung tabel pivot yang menjumlahkan, menghitung, merata-ratakan, dan sebagainya; yang mengelompokkan tanggal dan angka; serta yang menampilkan nilai sebagai persentase, selisih, atau total berjalan. Tabel pivot yang menampilkan nilai sebagai peringkat atau sebagai bagian dari induknya, yang memiliki kelompok item yang dibuat secara manual, atau yang memakai model data, ditampilkan dan disimpan sebagaimana tersimpan, dan perintah akan memberi tahu Anda bahwa tabel tersebut tidak dapat diubah.

Klik sel mana pun dari tabel pivot. Tab **Tabel Pivot** akan muncul.

## Segarkan

**Segarkan** membaca sel tempat tabel pivot dibuat dan menghitung ulang laporan. Entri baru ditambahkan setelah entri yang sudah ada; entri yang sudah tidak ada akan dibuang. Lebar kolom dan tata letak yang Anda pilih tetap dipertahankan. **Segarkan Semua**, pada tab **Data** dan tab **Tabel Pivot**, melakukan hal yang sama untuk setiap tabel pivot dalam buku kerja.

Jika laporan akan tumbuh menimpa sel yang sudah berisi sesuatu, JeffCrunch tidak menyegarkannya. JeffCrunch akan memberi tahu sel mana yang menghalangi. Kosongkan sel tersebut atau pindahkan tabel pivot, lalu segarkan lagi.

**Urungkan** membatalkan penyegaran dalam satu langkah.

## Ubah Sumber Data

**Ubah Sumber Data** meminta sel tempat daftar berada, termasuk baris pertama berisi nama. Ketikkan seperti `Sheet1!A1:D100`, atau ketikkan nama sebuah tabel atau nama yang Anda buat. JeffCrunch membaca sel tersebut dan menghitung ulang laporan. Jika sebuah bidang dalam daftar memiliki nama yang sama di sel baru, posisinya di laporan tetap dipertahankan.

Anda juga dapat mengarahkan tabel ke rentang di berkas lain. Di dalam kotak, pilih **Rentang dalam berkas lain**, pilih berkasnya, lalu ketikkan rentang di dalamnya. Memilih **Rentang dalam buku kerja ini** akan mengarahkan tabel kembali ke sel di sini. Setiap perubahan tersebut adalah satu langkah Urungkan.

## Data di berkas lain

Tabel pivot yang dibuat dari berkas lain menyimpan data asalnya di dalam buku kerja ini, sehingga Anda dapat membuka, mengubah, dan menyimpan buku kerja meskipun berkas lainnya sudah tidak ada. **Segarkan** membaca ulang berkas lain. Jika berkas tersebut telah dipindahkan, hilang, terlalu besar, bukan buku kerja, atau tidak lagi memiliki rentang tersebut, tabel tetap menyimpan data yang dimilikinya, dan sebuah pesan memberi tahu bahwa berkas tidak dapat dibaca. Berkas yang berada di komputer lain di jaringan Anda tidak dibaca sampai Anda sendiri memilihnya di **Ubah Sumber Data**. Satu penyegaran membaca setiap berkas satu kali, dan paling banyak 32 berkas, 1 GB, dan 30 detik secara keseluruhan; tabel yang melampaui batas itu tetap menyimpan datanya.

Jika sebuah buku kerja menyatakan bahwa tabelnya harus dibaca ulang saat dibuka, dan data tabel berada di berkas lain, JeffCrunch akan bertanya terlebih dahulu, dengan cara yang sama seperti untuk tautan ke buku kerja lain. Sampai Anda menjawab ya, tidak ada berkas yang dibaca.

Buku kerja yang disimpan sebagai .xlsx menyimpan lokasi berkas. Memilih berkas di dalam kotak akan menyimpan alamat lengkapnya. Buku kerja yang dibuat program lain, yang tabelnya merujuk ke berkas dengan jalur pendek seperti `Harga.xlsx`, tetap menyimpan jalur tersebut, dan JeffCrunch mencari berkas di folder yang sama dengan buku kerja. Ketika Anda menggunakan **Simpan Sebagai** untuk menyimpan buku kerja di folder lain, jalur seperti itu ditulis ulang agar tetap menunjuk berkas yang sama. Penyegaran tidak mengikuti tautan lain yang dimiliki berkas tersebut ke berkas lain.

## Hapus

**Hapus** memiliki dua pilihan. **Hapus Filter** menghapus setiap filter dan menampilkan kembali semua entri. **Hapus Semua** mengeluarkan setiap bidang dari laporan dan membiarkannya kosong, siap dibangun kembali.

## Telusuri detail dan telusuri ringkasan

## Halaman Filter Laporan

Filter berada di atas tabel pivot dan memungkinkan Anda melihat satu item sekaligus, misalnya satu bulan. **Tampilkan Halaman Filter Laporan** pada tab **Tabel Pivot** membuat satu halaman untuk setiap item sekaligus. Setiap halaman adalah lembar baru, dinamai sesuai item, dengan salinan tabelnya sendiri. Filter pada setiap salinan diatur ke item tersebut. Jika tabel memiliki lebih dari satu filter, Anda memilih mana yang akan digunakan. Satu **Urungkan** menghapus semua halaman tersebut.

Ketika laporan memiliki lebih dari satu bidang di barisnya, sebuah item dari bidang pertama dapat dibuka atau ditutup. Klik sel yang berisi nama item, lalu pilih **Telusuri Ringkasan** untuk menutupnya: baris dari bidang berikutnya di bawahnya disembunyikan dan hanya totalnya yang tetap ditampilkan. **Telusuri Detail** membukanya kembali. Item dari bidang terakhir tidak memiliki apa pun di bawahnya. Masing-masing adalah satu Urungkan.

## Urutkan dan saring dari laporan

Klik nama item dalam laporan (nama di samping atau di bagian atas, atau judul bidang di samping) lalu pilih **Urutkan A–Z** atau **Urutkan Z–A** untuk mengurutkan item bidang tersebut. Klik angka pada kolom **Total Keseluruhan** untuk mengurutkan baris berdasarkan nilai tersebut. Sel tidak pernah diurutkan satu per satu: laporan dihitung ulang dalam urutan baru, sebagai satu langkah **Urungkan**. Untuk mengurutkan berdasarkan nilai di kolom lain, buka **Pengaturan Bidang**. Jika Anda mengklik tempat yang bukan item, JeffCrunch akan memberi tahu Anda apa yang harus diklik.

**Saring** pada tab Data, dengan kursor pada sebuah item, membuka **Pengaturan Bidang** untuk bidang tersebut, tempat filter berada. Fitur ini tidak memberi filter pada sel lembar.

## Pilih dan pindahkan

**Pilih** pada tab **Tabel Pivot** memilih sebagian laporan: **Seluruh Tabel Pivot**, **Nilai** (angka), atau **Label** (nama di samping; jika laporan tidak memiliki nama di samping, nama di bagian atas). **Pindahkan Tabel Pivot…** meminta sel pada lembar yang sama dan menggambar ulang laporan dengan sel pertamanya di sana. Sel yang ditinggalkan akan dikosongkan. Rumus yang menunjuk ke sel laporan akan mengikutinya, seperti saat Anda memotong dan menempel. Jika tempat baru sudah berisi sesuatu, JeffCrunch tidak memindahkan laporan dan memberi tahu Anda. Satu **Urungkan** memindahkannya kembali.

## Panel bidang

**Daftar Bidang** pada tab **Tabel Pivot** membuka panel **Bidang Tabel Pivot**. Panel ini mencantumkan bidang daftar dengan kotak di sebelahnya, dan di bawahnya empat tempat: **Filter**, **Kolom**, **Baris**, dan **Nilai**.

- Centang bidang untuk menambahkannya. Bidang yang hanya berisi angka masuk ke **Nilai** dan dijumlahkan; bidang lain masuk ke **Baris**.
- Hapus centang bidang untuk mengeluarkannya dari semua tempat.
- Klik bidang di salah satu dari empat tempat, lalu pilih **Pindahkan Ke** untuk memindahkannya ke tempat lain. Kata **Pindahkan Ke Atas** dan **Pindahkan Ke Bawah** mengubah urutannya di tempatnya, dan **Hapus Bidang** mengeluarkannya.
- Jika ada lebih dari satu nilai, sebuah baris bernama **Nilai** muncul di **Kolom**. Pindahkan ke **Baris** untuk menempatkan nilai di samping.
- **Pengaturan Bidang Nilai** (klik ganda pada nilai, atau tombolnya) mengatur nama yang ditampilkan laporan untuk nilai tersebut dan cara penjumlahannya: **Jumlah**, **Hitung**, **Hitung Angka**, **Rata-rata**, **Maks**, **Min**, **Hasil Kali**, **StdDev** dan **StdDevp** (simpangan baku sampel, atau dari semua nilai), serta **Var** dan **Varp** (varians dari keduanya). Pengaturan ini juga menentukan cara nilai ditampilkan dan format angkanya. Lihat bagian berikutnya.
- **Pengaturan Bidang** (klik ganda pada bidang di Filter, Kolom, atau Baris, atau tombolnya) mengatur satu bidang. Lihat "Pengaturan Bidang".

Setiap perubahan adalah satu langkah **Urungkan**.

## Tampilkan Nilai Sebagai, dan format angka sebuah nilai

Dalam **Pengaturan Bidang Nilai**, **Tampilkan nilai sebagai** mengubah apa yang ditampilkan sebuah sel laporan.

- **% dari Total Keseluruhan**: sel dibagi total seluruh laporan. Dalam contoh, Timur pada Januari adalah 15 dari 49, yaitu 30,6%.
- **% dari Total Kolom** dan **% dari Total Baris**: sel dibagi total kolomnya, atau total barisnya.
- **Indeks**: perbandingan sel dengan nilai yang akan dihasilkan barisnya dan kolomnya jika data tersebar merata. Angka di atas 1 berarti lebih dari bagian yang merata.
- **Selisih Dari**, **% Dari**, dan **% Selisih Dari**: sel dibandingkan dengan item lain dari sebuah bidang. Pilih **Bidang dasar** (bidang di Baris atau Kolom) dan **Item dasar** (salah satu itemnya, atau item sebelum atau sesudahnya). Misalnya, dengan Bulan sebagai bidang dasar dan Jan sebagai item dasar, Februari menunjukkan seberapa banyak lebih atau kurang dibanding Januari. Item dasar itu sendiri dikosongkan untuk selisih, dan bernilai 100% untuk % Dari.
- **Total Berjalan Dalam**: setiap sel menjumlahkan sel-sel sebelumnya sepanjang bidang dasar.
- **Peringkat dari Terkecil ke Terbesar** dan **Peringkat dari Terbesar ke Terkecil**: setiap sel menampilkan tempatnya, 1, 2, 3, dan seterusnya, di antara sel-sel bidang dasar pada baris atau kolom yang sama. Peringkat 1 adalah angka terkecil, atau terbesar.
- **% dari Total Baris Induk** dan **% dari Total Kolom Induk**: setiap sel menampilkan bagian dari induknya. Induk sebuah item adalah item satu tingkat di atasnya, seperti tahun yang memuat bulan. Item tanpa induk ditampilkan sebagai bagian dari total keseluruhan.

**Format angka** menerima kode format, seperti `0.00`, `#,##0`, atau `0.0%`. Biarkan kosong untuk mempertahankan format yang dimiliki sel. Nilai yang ditampilkan sebagai persentase mendapat `0.00%` kecuali Anda memilih format lain. Sel-sel laporan langsung menggunakan format tersebut. **Urungkan** membatalkannya bersama angka-angkanya.

## Pengaturan Bidang

Pilih bidang di kotak **Filter**, **Kolom**, atau **Baris**, lalu pilih **Pengaturan Bidang** pada tab **Tabel Pivot** (atau klik ganda bidang tersebut).

- **Nama kustom** mengubah nama yang ditampilkan laporan untuk bidang tersebut.
- **Subtotal**: **Otomatis** menampilkan total untuk setiap kelompok bidang, **Tidak ada** tidak menampilkannya.
- **Tampilkan label item dalam**: bentuk ringkas, garis besar, atau tabel, seperti pada Tata Letak Laporan.
- **Sisipkan baris kosong setelah setiap item** menambahkan baris kosong setelah setiap kelompok.
- **Ulangi label item** menampilkan nama item luar pada setiap baris kelompoknya (bentuk garis besar dan tabel).
- **Urutkan**: pertahankan urutan item (manual), atau urutkan A ke Z atau Z ke A berdasarkan label. **Terkecil ke terbesar berdasarkan nilai** dan **Terbesar ke terkecil berdasarkan nilai** mengurutkan item berdasarkan angka pada bidang nilai. Laporan mempertahankan urutan ketika data berubah.
- **Saring** menyembunyikan item berdasarkan labelnya (dimulai dengan, diakhiri dengan, berisi, sama dengan) atau berdasarkan nilai (lebih besar dari, lebih kecil dari, di antara, dan sebagainya), atau hanya menyimpan beberapa item teratas atau terbawah berdasarkan nilai. Filter dihitung ketika Anda memilih OK. Filter menyembunyikan item yang tidak disertakan; kotak centang di bawah menunjukkan item mana, dan Anda dapat mencentang item untuk menampilkannya kembali.
- **Tampilkan item ini** adalah daftar item bidang dengan satu kotak centang di setiap item. Hapus centang untuk menyembunyikan item, dan totalnya tidak menyertakannya.

## Mengelompokkan tanggal dan angka

Pilih bidang berisi tanggal atau angka pada **Baris** atau **Kolom**, lalu pilih **Kelompokkan Bidang** pada tab **Tabel Pivot**. Kelompok dibuat dari data, sehingga kolom tersebut hanya boleh berisi angka atau tanggal, tanpa teks dan tanpa sel kosong.

- **Tanggal**: centang apa yang akan dikelompokkan: **Detik**, **Menit**, **Jam**, **Hari**, **Bulan**, **Kuartal**, atau **Tahun**. Bagian terkecil yang Anda centang tetap berada pada bidang. Untuk setiap bagian yang lebih besar, JeffCrunch menambahkan sebuah bidang, dinamai sesuai bagian itu (misalnya **Tahun**), dan meletakkannya sebelum bidang tanggal di tempat yang sama. **Mulai dari** dan **Berakhir pada** adalah tanggal pertama dan terakhir; biarkan seperti semula untuk memakai tanggal terkecil dan terbesar dalam data. Tanggal sebelum awal atau sesudah akhir masuk ke dua kelompok tambahan, yang diawali dengan `<` dan `>`.
- **Angka**: **Mulai dari**, **Berakhir pada**, dan **Per** membuat kelompok seperti 1-10, 11-20, dan seterusnya.

**Pisahkan Kelompok** menghapus kelompok dan bidang yang ditambahkan untuknya. Penyegaran membuat kelompok kembali dari data baru. Ketika dua tabel pivot dibuat dari data yang sama, kelompok tidak dapat dibuat, karena kelompok merupakan bagian dari data yang mereka gunakan bersama.

## Bidang terhitung

Bidang terhitung adalah bidang yang Anda buat dari sebuah rumus. Bidang ini menggunakan bidang lain dari daftar. Misalnya, bonus sebesar sepersepuluh jumlah adalah `=Jumlah*0,1`.

Pilih **Bidang Terhitung** pada tab **Tabel Pivot**. Ketik nama dan rumus. Tulis nama bidang dalam rumus, atau klik ganda pada bidang di daftar **Bidang** untuk memasukkannya. Tulis nama yang mengandung spasi dengan tanda kutip tunggal, seperti `='Harga satuan'*Jumlah`. Anda dapat memakai angka, `+ - * / ^ %`, perbandingan, dan beberapa fungsi seperti `IF`, `ROUND`, `SUM`, `MIN`, `MAX`, `AVERAGE`, dan `ABS`.

Pilih **Tambah**. Bidang baru dimasukkan ke kotak **Nilai**. Bidang ini juga muncul di daftar bidang, tempat Anda dapat mencentang atau menghapus centangnya seperti bidang lain. Bidang ini tidak dapat ditempatkan di baris, kolom, atau filter.

Bidang terhitung dihitung di setiap sel laporan. Nama bidang mewakili total bidang tersebut di dalam sel, sehingga `=Jumlah*Jumlah` mengkuadratkan total sel. Rumus tidak mengkuadratkan setiap baris lalu menjumlahkannya. Total keseluruhan menggunakan total dari seluruh daftar.

**Rumus Daftar** (di samping **Bidang Terhitung**) membuat lembar baru yang menyebutkan setiap bidang terhitung beserta rumusnya, serta setiap item terhitung dengan rumusnya, bidangnya, dan urutan penyelesaiannya. **Urungkan** menghapus sel-selnya, dan Urungkan lagi menghapus lembarnya.

Untuk mengubah sebuah bidang, pilih namanya di kotak **Nama**. Rumusnya akan ditampilkan. Ubah rumus itu lalu pilih **Ubah**. **Hapus** menghapus bidang dan nilainya. Setiap langkah tersebut adalah satu langkah **Urungkan**. Bidang terhitung disimpan bersama berkas dan dipertahankan ketika laporan disegarkan. Dua tabel pivot yang dibuat dari data yang sama tidak dapat memilikinya, karena bidang terhitung merupakan bagian dari data yang mereka gunakan bersama.

## Item terhitung

Item terhitung adalah item yang Anda buat dari item lain dalam bidang yang sama. Misalnya, bidang Wilayah memiliki item Timur dan Barat. Item baru bernama Keduanya dapat berisi `=Timur+Barat`.

Klik sel di dalam tabel pivot, lalu pilih **Item Terhitung** pada tab **Tabel Pivot**. Pilih **Bidang**. Bidang tersebut harus berada di baris atau kolom. Ketik **Nama** dan **Rumus**. Tulis nama item dalam rumus, atau klik ganda pada item di daftar **Item** untuk memasukkannya. Tulis nama yang mengandung spasi dengan tanda kutip tunggal, seperti `='Timur Besar'+Barat`. Anda dapat memakai angka, `+ - * / ^ %`, dan tanda kurung.

Item baru mendapat satu baris di laporan. Pada setiap kolom, item tersebut menampilkan rumus yang dihitung dari baris item yang disebutkannya. Item baru ikut dihitung dalam total. Total berupa jumlah, seperti total keseluruhan atau subtotal, menambahkan baris item baru ke baris item lainnya. Jadi, dengan Timur bernilai 35, Barat 14, dan Keduanya (Timur ditambah Barat) 49, total keseluruhannya adalah 98. Jika item yang disebut rumus disembunyikan, sel menampilkan **#REF!**. Jika rumus menyebut item yang tidak ada, sel menampilkan **#NAME?**.

Untuk mengubah item, pilih namanya di kotak **Nama**. Rumusnya akan ditampilkan. Ubah rumus itu lalu pilih **Ubah**. **Hapus** menghapus item dan barisnya. Setiap langkah tersebut adalah satu langkah **Urungkan**. Item terhitung disimpan bersama berkas dan dipertahankan ketika laporan disegarkan. Dua tabel pivot yang dibuat dari data yang sama tidak dapat memilikinya, karena item terhitung merupakan bagian dari data yang mereka gunakan bersama.

### Urutan penyelesaian

Kadang-kadang satu sel memiliki dua item terhitung. Yang satu berada di barisnya dan yang lain di kolomnya. Urutan penghitungannya dapat mengubah hasilnya. Misalnya, item baris adalah `=Timur-Barat` dan item kolom adalah `=Jan+1`. Jika dihitung dengan satu urutan, sel bernilai (Timur - Barat) + 1. Dengan urutan lain, sel bernilai (Timur + 1) - (Barat + 1), yang merupakan angka berbeda.

**Urutan Penyelesaian** pada tab **Tabel Pivot** mencantumkan item terhitung sesuai urutan penghitungannya. Item yang lebih rendah dalam daftar dihitung paling akhir. Pilih sebuah item lalu klik **Pindahkan Ke Atas** atau **Pindahkan Ke Bawah**. Urutan ini disimpan bersama berkas sebagai urutan item, dan program lain membacanya dengan cara yang sama. **Rumus Daftar** menunjukkan urutan setiap item.

## Menampilkan baris di balik sebuah nilai

Klik ganda sebuah nilai pada tabel pivot, atau pilih **Tampilkan Detail** pada tab **Tabel Pivot**. JeffCrunch membuat lembar baru, dinamai Detail 1, 2, dan seterusnya, dengan baris-baris daftar yang membentuk angka tersebut. Nama bidang berada di baris pertama. F2 tetap dapat mengedit sel, jika sel tersebut dapat diedit. **Urungkan** menghapus baris-barisnya, dan Urungkan lagi menghapus lembarnya.

## Perluas dan ciutkan

Bidang yang item-itemnya memiliki item lain di bawahnya dapat menampilkan atau menyembunyikan baris di bawah itemnya. **Perluas Seluruh Bidang** dan **Ciutkan Seluruh Bidang** melakukannya untuk setiap item dari bidang yang Anda pilih di panel.

## Opsi Tabel Pivot

**Opsi** pada tab **Tabel Pivot** membuka kotak dengan pilihan tabel.

- **Nama** adalah nama tabel pivot. Tidak ada tabel pivot lain dalam buku kerja yang boleh memiliki nama yang sama.
- **Untuk nilai kesalahan tampilkan** dan **Untuk sel kosong tampilkan** menempatkan teks buatan Anda di sel-sel tersebut.
- **Gabungkan dan pusatkan sel dengan label**, **Sesuaikan lebar kolom saat tabel diperbarui**, dan **Pertahankan format sel saat tabel diperbarui** disimpan bersama tabel.
- **Tampilkan total keseluruhan untuk baris** dan **untuk kolom** sama dengan pilihan Total Keseluruhan.
- **Segarkan data saat berkas dibuka** membaca ulang sel setiap kali buku kerja dibuka. Ini adalah satu langkah Urungkan, seperti penyegaran lainnya.

## Gaya: judul, pita, dan galeri

**Opsi Gaya** pada tab **Tabel Pivot** menyalakan atau mematikan baris judul, kolom pertama (judul baris), serta pita baris dan pita kolom. **Gaya** memiliki galeri tampilan, dan **Hapus Gaya** menghilangkan tampilan tersebut. Tampilan ini digambar dengan cara yang sama seperti tampilan tabel. **Baris Kosong** dan **Ulangi Label** mengatur baris kosong dan label yang diulang untuk setiap bidang baris sekaligus.

## Desain: subtotal, total keseluruhan, dan tata letak

- **Subtotal** menampilkan atau menyembunyikan total setiap kelompok, di bagian atas atau bawah kelompok. Ketika ada lebih dari satu bidang di Baris, total setiap bidang luar menjadi subtotal.
- **Total Keseluruhan** memiliki empat pilihan: nonaktif untuk baris dan kolom, aktif untuk keduanya, aktif hanya untuk baris (satu kolom total di sebelah kanan, untuk setiap baris), dan aktif hanya untuk kolom (satu baris total di bagian bawah).
- **Tata Letak Laporan** adalah bentuk label. Dalam bentuk **ringkas**, semua bidang Baris berbagi satu kolom, dan kelompok baru ditampilkan sedikit ke kanan. Dalam bentuk **garis besar**, setiap bidang memiliki kolomnya sendiri, dan setiap kelompok memiliki satu baris sendiri di atas itemnya. Dalam bentuk **tabel**, setiap bidang memiliki kolomnya sendiri dan nama kelompok berada di baris pertamanya, dengan subtotal di bawah kelompok.

## Daftar yang sama, dengan filter

Pindahkan **Bulan** dari **Kolom** ke **Filter**. Laporan kehilangan kolomnya, dan sebuah baris di atasnya menampilkan **Bulan** dan **(Semua)**. Angkanya kini menjadi total setiap wilayah untuk semua bulan.

## Bagan pivot

Klik sel di dalam tabel pivot, lalu pilih **Sisipkan**, lalu **Bagan Pivot**. JeffCrunch membuat bagan kolom dari nilai tabel. Total keseluruhan tidak disertakan. Bagan ditandai dalam berkas sebagai bagan dari tabel pivot. Bagan ini membaca sel tabel, sehingga angkanya berubah ketika Anda menyegarkan tabel atau mengubah tata letaknya. Jika tabel bertambah baris atau kolom, buat bagan kembali, karena bagan menyimpan sel tempat ia dibuat. Bagan pivot yang berasal dari berkas ditampilkan sebagaimana tersimpan.

## Pengiris dan linimasa

Pengiris adalah sekumpulan tombol yang menyaring tabel pivot, sedangkan linimasa adalah penggeser yang melakukan hal yang sama untuk tanggal.

Klik sel di dalam tabel pivot, lalu klik **Pengiris** pada tab Tabel Pivot. Panel Pengiris terbuka dan mencantumkan pengiris serta linimasa dalam buku kerja. Pengiris memiliki satu tombol untuk setiap item bidangnya. Tombol yang berwarna biru adalah item yang ditampilkan tabel.

Klik sebuah tombol untuk hanya menampilkan item tersebut. Klik lagi untuk menampilkan semua item. Tahan **Ctrl** lalu klik untuk menambahkan item ke item yang sudah ditampilkan, atau menghapusnya. Setiap klik adalah satu langkah Urungkan, dan Urungkan mengembalikan tabel. Ketika Anda menyimpan, berkas menyimpan pilihan pengiris.

Pengiris yang berasal dari berkas juga digambar di atas sel, di tempat berkas menempatkannya. Pengiris menampilkan judulnya dan satu tombol untuk setiap item. Tombol yang berwarna biru adalah item yang ditampilkan tabel. Klik sebuah tombol untuk hanya menampilkan item tersebut, tahan **Ctrl** lalu klik untuk menambahkan item atau menghapusnya, dan klik ikon corong di pojok kanan atas untuk menampilkan kembali semua item. Sekali klik adalah satu langkah Urungkan. Ketika tabel disaring dengan cara lain, atau Anda memilih Urungkan, tombol-tombolnya mengikuti. Jika pengiris terlalu kecil untuk menampilkan semua tombolnya, bilah gulir muncul di sisi kanannya: putar roda mouse di atas pengiris, klik di atas atau di bawah gagang bilah, atau seret gagangnya untuk mencapai sisanya. Tahan **Shift** lalu klik tombol kedua untuk memilih seluruh rangkaian item dari tombol pertama yang Anda klik sampai tombol ini; tahan **Shift** dan **Ctrl** untuk menambahkan rangkaian itu ke item yang sudah dipilih. Pengiris yang dicetak tidak dapat digulir, sehingga yang dicetak hanyalah tombol yang muat, dan baris terakhirnya menyebutkan berapa item lagi yang tersisa. Pengiris yang menyaring tabel biasa, bukan tabel pivot, atau yang tabel pivotnya tidak ada di dalam berkas, digambar dengan judulnya dan kalimat yang menyatakan bahwa JeffCrunch belum dapat menggunakannya; pengiris itu tetap disimpan di dalam berkas seperti semula. Buku kerja yang dibuka hanya untuk dibaca, serta lembar yang dilindungi terhadap perubahan tabel pivot, tidak membiarkan klik menyaring tabel. Pengiris dicetak bersama lembar kecuali berkas menyatakan sebaliknya. Mengklik tombol pengiris akan menyaringnya, sedangkan mengklik judul atau tepinya akan memilih pengiris sebagai objek, seperti gambar. Pengiris yang dipilih memiliki gagang: seret untuk memindahkannya, seret gagang untuk mengubah ukurannya, atau tekan tombol panah untuk menggesernya. Tahan **Ctrl** atau **Shift** lalu klik judulnya untuk memilihnya bersama objek lain. Klik kanan pengiris untuk menu dengan **Hapus** dan panel **Pengiris**. Tekan **Delete** untuk menghapus pengiris yang dipilih: berkas kemudian tidak memiliki pengiris itu, dan filter yang diterapkannya pada tabel pivot tetap ada sampai Anda mengubahnya. Memindahkan, mengubah ukuran, dan menghapus masing-masing adalah satu langkah Urungkan, dan buku kerja yang dibuka hanya untuk dibaca, atau lembar yang dilindungi terhadap perubahan objek, tidak mengizinkannya.

Untuk mengoperasikan pengiris dengan papan ketik, tekan **F6** untuk pergi ke pengiris pertama di lembar (**Shift+F6** pergi ke yang terakhir). Lalu gunakan tombol panah, **Home**, **End**, **Page Up**, dan **Page Down** untuk bergerak di antara tombolnya, **Spasi** atau **Enter** untuk memilih tombol, **Ctrl+Spasi** untuk menambahkan tombol ke item yang dipilih atau menghapusnya, **Shift+Spasi** untuk memilih rangkaian dari tombol terakhir yang dipilih, dan **Ctrl+Alt+C** untuk menampilkan kembali semua item. Tekan **Esc** untuk melepaskan tombol (tombol panah kemudian menggeser pengiris, dan **Delete** menghapusnya; saat Anda berada di antara tombol, **Delete** tidak melakukan apa pun), dan **Esc** lagi untuk kembali ke sel. **F6** melanjutkan ke pengiris berikutnya, dan setelah yang terakhir kembali ke sel.

**Koneksi Laporan** menyatakan tabel pivot mana yang disaring oleh sebuah pengiris. Linimasa menampilkan rentang tanggal yang dipilihnya. JeffCrunch belum menggambar linimasa di atas sel atau mengubahnya. Keduanya disimpan di dalam berkas seperti saat disimpan.

## Batasan

Tabel pivot dapat memiliki hingga 2.000 bidang, daftar hingga lima juta baris, dan laporan hingga empat juta sel. Berkas yang melampaui batas ini ditampilkan sebagaimana tersimpan dan tidak dapat diubah. Membaca ulang seratus ribu baris dengan dua puluh kolom dan menghitung laporannya memakan waktu sekitar setengah detik pada komputer tempat ini diukur; komputer yang lebih lambat membutuhkan waktu lebih lama.
