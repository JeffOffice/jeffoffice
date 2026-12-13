# Mengetik di sel

<!-- keywords: bilah rumus diperluas, bilah rumus tinggi, beberapa baris, Ctrl+Shift+U, simbol, font simbol, karakter khusus, tombol pintas untuk simbol, koreksi otomatis, tanda kutip cerdas, tanda hubung, pecahan, tautan, alamat, kata tebal, sebagian sel, teks kaya, format sebagian teks, warnai kata, ketik, mengetik, masukkan, enter, edit, ubah, sel, entri, bilah rumus, F2, klik dua kali, Tab, Esc, batalkan, urungkan, ulangi, hapus, bersihkan, persen, mata uang, uang, tanggal, waktu, angka, teks, apostrof, rumus, sama dengan, ganti, batas, karakter -->

Untuk memasukkan sesuatu ke dalam sel, pilih sel tersebut dan mulai mengetik. Yang Anda ketik akan menggantikan isi sel. Tekan **Enter** untuk menyimpannya, atau **Esc** untuk membatalkannya dan membiarkan sel seperti semula.

## Tiga cara untuk memulai

- **Ketik langsung di sel.** Pilih sel dan ketik. Karakter pertama yang Anda ketik memulai entri, dan sel menampilkan apa yang Anda ketik saat Anda mengetik.
- **Edit isi sel.** Tekan **F2**, atau klik dua kali sel. Sel terbuka dengan isinya, dan kursor berada di akhir. Gunakan tombol panah untuk bergerak dalam teks.
- **Gunakan bilah rumus.** Klik di bilah rumus, yang berada di sebelah kotak Nama, lalu ketik di sana. Sel juga menampilkan apa yang Anda ketik.

Bilah rumus hanya memiliki satu baris. Untuk rumus panjang atau sel dengan beberapa baris teks, buat bilah ini lebih tinggi: tekan **Ctrl+Shift+U**, klik panah di ujung kanan bilah, atau pilih **Perluas Bilah Rumus** pada grup **Tampilkan** di tab Tampilan. Sebuah kotak empat baris kemudian menggantikan bilah. Kotak ini menampilkan entri yang sama, sehingga Anda dapat mengetik di salah satunya, dan kotak ini mengikuti sel yang Anda pilih. Di dalam kotak, **Enter** menyimpan entri, **Alt+Enter** memulai baris baru, dan **Esc** membatalkan entri, seperti pada bilah. Tekan **Ctrl+Shift+U** lagi, atau klik panah, untuk kembali ke satu baris. JeffCrunch mengingat pilihan Anda untuk saat Anda memulai program berikutnya. Kotak ini tidak memberi warna pada alamat sel dalam rumus, seperti yang dilakukan bilah satu baris.

Saat Anda mengetik di atas sel, tombol panah menyelesaikan entri dan memindahkan pilihan. Saat Anda mengedit isi sel, tombol panah bergerak dalam teks. Tekan **F2** untuk berpindah dari satu mode ke mode lainnya.

## Menyelesaikan entri

| Tombol | Fungsinya |
| --- | --- |
| Enter | Simpan entri, dan pindah ke bawah (atau sesuai pengaturan di **Berkas > Opsi > Pengeditan**) |
| Shift+Enter | Simpan entri, dan pindah ke arah sebaliknya |
| Ctrl+Enter | Masukkan entri ke semua sel yang dipilih, dan tetap di tempat Anda |
| Tab | Simpan entri, dan pindah ke kanan |
| Shift+Tab | Simpan entri, dan pindah ke kiri |
| Tombol panah | Simpan entri, dan pindah satu sel (hanya saat Anda mengetik di atas sel) |
| Esc | Batalkan entri |
| Alt+Enter | Mulai baris baru di dalam sel |
| Ctrl+; | Masukkan tanggal hari ini (di dalam entri, saat Anda sedang mengetik) |
| Ctrl+Shift+; | Masukkan waktu sekarang |
| Alt+Panah Bawah | Tampilkan kata-kata yang sudah ada di kolom, dan pilih salah satu |

**Ctrl+Enter** dengan beberapa sel dipilih memasukkan apa yang Anda ketik ke semuanya. Rumus ditulis untuk sel tempat Anda mengetik, dan di setiap sel lain rumus itu dibaca seperti salinannya: mengetik **=A1** dengan blok E6:F7 dipilih menghasilkan **=B2** di F7. Ini merupakan satu langkah Urungkan.

**Alt+Panah Bawah** pada sebuah sel menampilkan, berurutan dan masing-masing sekali, kata-kata dalam sel di atas dan di bawahnya yang tidak dipisahkan oleh sel kosong. Memilih salah satu akan mengetikkannya. Sel yang memiliki daftar sendiri akan menampilkan daftar tersebut.

Di **Berkas > Opsi > Pengeditan**, pilih apakah **Enter** memindahkan pilihan ke bawah, ke kanan, ke atas, atau ke kiri, atau tidak memindahkannya sama sekali.

Jika Anda mengetik di beberapa sel sepanjang satu baris dengan **Tab**, lalu menekan **Enter**, pilihan akan turun ke baris berikutnya, di kolom tempat Anda memulai. Jika Anda memilih satu blok sel terlebih dahulu, **Enter** dan **Tab** bergerak melalui blok tersebut.

## Koreksi otomatis saat mengetik

Saat Anda mengetik spasi atau tanda seperti titik setelah sebuah kata, JeffCrunch dapat memperbaiki kata tersebut saat Anda selesai menulisnya. Ia memperbaiki kesalahan mengetik yang umum (seperti "teh" menjadi "the"), dua huruf kapital di awal kata, huruf kecil yang memulai kalimat atau nama hari, dan tanda kutip lurus (menjadi tanda kutip melengkung). Ia juga mengubah dua tanda hubung di antara kata menjadi tanda pisah panjang, serta 1/2, 1/4, dan 3/4 menjadi ½, ¼, dan ¾ bila entri berisi kata. Angka seperti 1/2 yang diketik sendirian tetap menjadi tanggal atau pecahan, seperti biasa.

Setiap perbaikan adalah langkah tersendiri. Tekan **Ctrl+Z** tepat setelah suatu perbaikan untuk membatalkan perbaikan itu saja dan mempertahankan apa yang Anda ketik. Tidak ada yang diubah dalam rumus: entri yang diawali tanda sama dengan, atau tanda plus atau minus lalu rumus, tetap seperti yang Anda ketik. Alamat web (seperti https://example.org) atau alamat email yang menjadi seluruh entri akan menjadi tautan di selnya saat Anda menyelesaikan entri, jika **Ubah alamat web menjadi tautan saat mengetik** diaktifkan.

Aktifkan atau nonaktifkan fitur ini di **Berkas > Opsi > Pemeriksaan**. Kata yang salah eja ditandai saat Anda mengetik: lihat [Ejaan](notes-links).

## Format sebagian teks

Beberapa kata dalam sel dapat tampil berbeda dari sisanya. Misalnya, satu kata dapat dibuat tebal atau merah.

1. Tekan F2 untuk mengedit sel (atau klik dua kali).
2. Pilih kata yang ingin Anda ubah, dengan Shift dan tombol panah atau dengan mouse.
3. Gunakan **Tebal**, **Miring**, **Garis Bawah**, **Coret**, **Font**, **Ukuran Font**, atau **Warna Font** pada tab **Beranda**, atau Ctrl+B, Ctrl+I, dan Ctrl+U.
4. Tekan Enter.

Hanya kata yang Anda pilih yang berubah. Sisa sel tetap mempertahankan tampilan sel itu sendiri. Saat Anda mengedit, sel, bilah rumus, dan bilah rumus diperluas menampilkan setiap bagian dengan tampilannya masing-masing. Rumus dan entri yang lebih panjang dari 20.000 karakter ditampilkan dalam satu tampilan sampai Anda menekan Enter. Jika kemudian Anda mengetik atau menghapus kata, format akan ikut bergerak bersama kata tersebut. Memilih font atau ukuran tanpa kata yang dipilih akan mengubah seluruh sel, seperti biasa.

## Mini bilah alat

Sebuah bilah kecil berisi format yang paling sering Anda gunakan muncul di dekat tempat Anda bekerja, sehingga Anda tidak perlu naik ke pita. Bilah ini tidak pernah mengambil alih keyboard dari sel: apa yang sedang Anda ketik tetap di tempatnya.

- **Teks terpilih dalam sel:** pilih kata dengan mouse saat Anda mengedit sel, dan bilah akan muncul di atasnya. Bilah ini memiliki kotak **font** dan **ukuran**, **Tebal**, **Miring**, **Garis Bawah**, **Tingkatkan Ukuran Font**, **Kurangi Ukuran Font**, dan **Warna Font**. Perintah ini hanya mengubah kata yang Anda pilih, sama seperti pada pita.
- **Sel terpilih:** klik kanan sel, dan bilah berada di bagian atas menu pintas. Bilah ini juga memiliki **Warna Isian**, **Bingkai**, **Mata Uang**, **Gaya Persen**, **Gaya Koma**, **Tambah Desimal**, **Kurangi Desimal**, **Gabungkan dan Tengahkan**, dan **Salin Format**. Ini adalah perintah pita itu sendiri, dan masing-masing merupakan satu langkah yang dapat diurungkan.

Bilah di atas teks terpilih memudar saat Anda menjauhkan penunjuk darinya, dan hilang saat penunjuk berada jauh. Bilah juga hilang saat Anda mengetik, menekan Esc, atau menggulir. Untuk mematikan bilah, hapus centang **Tampilkan Mini Bilah Alat saat memilih** pada halaman **Umum** di **Berkas > Opsi**; aplikasi JeffOffice lainnya juga mengikuti pilihan itu. Tombol Analisis Cepat yang muncul di bawah rentang yang dipilih tidak tersedia dalam versi ini.

Sel yang memiliki format di dalam teks dari program lain akan menampilkannya, mempertahankannya, dan menyimpannya kembali. Sel yang Anda ubah tetap mempertahankan format di dalamnya. Format di dalam teks berlaku untuk teks, bukan untuk angka atau rumus. Salinan yang disimpan sebagai berkas .xls versi lama atau sebagai .ods tetap menyimpan kata-katanya, dan penyimpanan akan memberi tahu Anda bahwa format di dalamnya tidak dipertahankan.

## Hasil dari yang Anda ketik

JeffCrunch membaca apa yang Anda ketik sesuai pengaturan komputer Anda. Tanda desimal, tanda ribuan, tanda mata uang, dan urutan hari dan bulan dalam tanggal semuanya berasal dari pengaturan tersebut. Angka yang Anda ketik di sel yang belum memiliki format sendiri akan diberi format yang menampilkannya seperti cara Anda mengetiknya.

| Anda mengetik | Sel menyimpan | Dan menampilkan |
| --- | --- | --- |
| 1234.5 | angka 1234.5 | 1234.5 |
| 5% | angka 0,05 | 5% |
| $12.50 | angka 12,5 | $12.50 |
| 1 1/2 | angka 1,5 | 1 1/2 |
| 3/4/2025 | tanggal, sebagai jumlah hari | 3/4/2025 |
| 10:30 PM | waktu, sebagai bagian dari hari | 10:30 PM |
| TRUE | nilai logika benar | TRUE |
| #N/A | galat #N/A | #N/A |
| =B2*2 | rumus | hasil rumus |
| lainnya | teks | teks itu sendiri |

Sel yang sudah memiliki format sendiri, seperti persen atau tanggal, tetap mempertahankannya. Sel yang formatnya **Teks** menyimpan semua yang Anda ketik sebagai teks, kecuali rumus.

Untuk menyimpan sesuatu yang terlihat seperti angka sebagai teks, seperti kode **007**, ketik tanda apostrof terlebih dahulu: **'007**. Tanda apostrof bukan bagian dari teks. Saat Anda mengedit sel, tanda ini akan terlihat kembali.

## Rumus

Rumus diawali dengan tanda sama dengan. Misalnya, **=B2*2** menggandakan angka di B2. Ketik nama fungsi dengan huruf kapital atau huruf kecil; JeffCrunch akan menulisnya dengan huruf kapital.

Nama fungsi selalu dalam bahasa Inggris, di setiap bahasa: ketik **SUM**, bukan nama yang diberikan bahasa Anda. Tanda di antara bagian rumus mengikuti pengaturan komputer Anda. Jika tanda desimal berupa koma, seperti dalam bahasa Jerman dan Prancis, Anda memisahkan argumen fungsi dengan titik koma dan menulis koma dalam angka: **=SUM(A1;A2)*0,5**. Bilah rumus dan **F2** menampilkan rumus dengan cara yang sama. Jika tanda desimal berupa titik, Anda memisahkan argumen dengan koma: **=SUM(A1,A2)*0.5**. Berkas selalu menyimpan bentuk yang dibaca setiap program, dengan koma di antara argumen dan titik dalam angka, sehingga berkas dibuka dengan sama di mana pun.

Jika rumus memiliki kesalahan, seperti tanda kurung yang tidak pernah ditutup, JeffCrunch akan memberi tahu apa yang salah, dan entri tetap seperti yang Anda ketik, dengan kursor di dekat kesalahan, sehingga Anda dapat memperbaikinya. Tidak ada yang berubah sampai rumus benar.

Sel dapat menampung hingga 32.767 karakter, dan rumus hingga 8.192. JeffCrunch akan memberi tahu Anda jika entri lebih panjang dari itu.

## Membersihkan sel

Pilih sel dan tekan **Delete**. Ini menghapus isi sel dan mempertahankan formatnya, dan merupakan satu langkah yang dapat Anda urungkan. JeffCrunch dapat menghapus hingga 100.000 sel sekaligus.

Pada tab **Beranda**, tombol **Bersihkan** memiliki menu. **Hapus Semua** mengosongkan sel, format, catatan, komentar (utas dengan balasan), dan tautannya. Utas dengan lebih dari 500 komentar tetap disimpan, dan JeffCrunch akan memberi tahu Anda, karena Urungkan tidak dapat mengembalikan komentar yang tidak pernah dibacanya. **Hapus Format** mempertahankan isi sel dan mengembalikan format biasa. **Hapus Isi** sama dengan **Delete**. **Hapus Komentar dan Catatan** hanya menghapus catatan dan komentar dari sel yang dipilih. **Hapus Hiperlink** hanya menghapus tautan, dan sel tetap memiliki tekstnya. Pilihan yang tidak berlaku dibuat redup jika sel yang dipilih tidak memiliki apa pun untuk dihapus.

## Urungkan dan Ulangi

**Ctrl+Z** mengurungkan perubahan terakhir, dan **Ctrl+Y** mengulanginya. Keduanya juga ada di bilah alat cepat di bagian atas. Setiap sel yang Anda ketik adalah satu langkah, begitu pula setiap penghapusan. Urungkan mengembalikan sel seperti semula: nilainya, rumusnya, formatnya, dan rumus yang bergantung padanya. JeffCrunch mengingat hingga 1.000 langkah, lebih sedikit jika langkah-langkah itu mengubah sangat banyak sel, agar tidak memakan banyak memori.

**Mundur beberapa langkah sekaligus.** Pada bilah alat cepat, **Urungkan** dan **Ulangi** masing-masing memiliki panah di sebelahnya. Klik panah untuk melihat langkah-langkahnya, dengan yang terbaru di atas (hingga 100 yang ditampilkan). Gerakkan penunjuk ke bawah daftar untuk menandai berapa langkah yang Anda maksud (baris di bawah daftar menyebutkan, misalnya, "Urungkan 3 tindakan"), lalu klik untuk menjalankannya. Memilih langkah ketiga akan mengurungkan tiga langkah pertama. Langkah-langkah tetap berurutan, sehingga Ulangi mengembalikannya dengan cara yang sama.

## Ulangi

**F4** menjalankan perintah terakhir Anda lagi pada sel yang dipilih sekarang. Contoh: buat **A1** tebal, pilih **C4:C9**, lalu tekan **F4**, dan sel-sel di C4:C9 menjadi tebal, dalam satu langkah yang dapat diurungkan. Ulangi berfungsi untuk format, gaya sel, penghapusan, serta penyisipan dan penghapusan baris dan kolom. Tip pada tombol, atau perintah **Ulangi**, menyebutkan apa yang akan dilakukannya ("Ulangi Tebal"). **Ctrl+Y** juga mengulangi, tetapi hanya bila tidak ada langkah untuk diulangi (selama ada, **Ctrl+Y** adalah Ulangi). Saat Anda mengetik rumus, **F4** tetap mengubah referensi antara relatif dan tetap, seperti sebelumnya. Perintah yang membuka kotak dan mengetik di sel tidak diulangi.

## Saat JeffCrunch menghitung rumus

Saat Anda mengubah sel, JeffCrunch menghitung rumus yang bergantung padanya di latar belakang. Sel yang Anda ubah langsung menampilkan isi barunya, dan sel lainnya diperbarui sesaat kemudian; bilah status menampilkan **Menghitung** sampai selesai. Anda tetap dapat mengetik selama itu.

## Yang tidak dapat diubah

- Sel yang merupakan bagian dari **rumus larik** atau tabel data tidak dapat diubah sendiri. Untuk membuat rumus larik, pilih sel-sel yang akan diisinya, ketik rumus, lalu tekan **Ctrl+Shift+Enter**. Satu rumus kemudian mengisi semua sel, dan bilah rumus menampilkannya dalam kurung kurawal, seperti **{=A1:A3*2}**. Untuk mengubahnya, pilih sel mana pun dari larik, tekan **F2**, ubah rumus, dan tekan **Ctrl+Shift+Enter** lagi. Untuk menghapusnya, pilih semua selnya dan tekan **Delete**. Keduanya berlaku untuk seluruh larik, dalam satu langkah Urungkan. F2 pada sel mana pun dari larik membuka rumus larik itu, dan lembar yang dilindungi atau rentang sandi akan menolak atau meminta sandi seperti untuk sel lainnya. Menyalin larik, atau sebagiannya, dan mengisi dari salah satu selnya, menghasilkan nilai yang ditampilkannya, bukan rumus.
- Pada **lembar yang dilindungi**, sel yang terkunci tidak dapat diubah. Setiap sel terkunci kecuali buku kerja menyatakan sebaliknya. JeffCrunch akan memberi tahu Anda saat Anda mencobanya. Untuk mengubah sel, pilih Hapus Perlindungan Lembar pada tab Tinjau.
- Baris pertama **tabel** berisi nama kolomnya. Ketik nama baru di salah satu sel tersebut untuk mengganti nama kolom: rumus yang menggunakan nama lama akan mengikutinya, dan tabel dalam berkas tetap valid. Nama yang sudah dimiliki kolom lain akan diberi angka di belakangnya, nama tidak boleh kosong, dan **Delete** tidak menghapus baris itu.
- Buku kerja yang tidak dapat dibaca secara utuh dapat dilihat, tetapi tidak dapat diubah atau disimpan.
- Fungsi yang belum dimiliki JeffCrunch membuat rumus baru tanpa nilai di selnya; buku kerja meminta program yang membukanya untuk menghitung rumus tersebut.
- Pemformatan, pengurutan, dan temukan serta ganti akan hadir pada versi mendatang. Menyisipkan dan menghapus, potong dan tempel, isi, serta ukuran baris dan kolom dibahas di [Sisipkan dan hapus baris, kolom, dan sel](insert-delete), [Potong, salin, dan tempel](clipboard), [Isi sel dan jumlahkan](fill-sum), dan [Ubah lebar kolom dan tinggi baris](sizes).

## Memasukkan simbol

Klik **Sisipkan > Simbol > Simbol** untuk membuka kotak Simbol. Pilih karakter lalu klik **Sisipkan**, atau klik dua kali. Karakter akan disisipkan di kursor entri yang sedang Anda ketik. Jika Anda tidak sedang mengetik, entri sel itu sendiri akan terbuka dengan simbol ditambahkan di akhirnya, dan **Enter** memasukkannya ke sel. Contoh: dengan sel berisi kata *Total*, memilih tanda euro menghasilkan entri *Total€*. Simbol yang terakhir Anda gunakan ditampilkan lebih dulu.

**Ambil karakter dari font.** Pilih font di kotak **Font**, lalu pilih karakter. Karakter akan masuk dalam bagian tersendiri yang menggunakan font tersebut, dan sisa teks sel tetap menggunakan font sel. Contoh: dalam sel berisi *Total*, tanda centang yang dipilih dari font simbol menghasilkan *Total✓*, dengan hanya tanda centang yang menggunakan font itu. Dengan **(teks normal)** dipilih, font sel menggambar simbol, sehingga simbol yang tidak ada dalam font akan tampil sebagai kotak. Dalam rumus, hanya karakter yang dimasukkan.

**Karakter khusus.** Tab **Karakter Khusus** mencantumkan spasi dan tanda hubung tanpa pemisah kata, tanda hubung opsional, tanda pisah en dan em, spasi en dan em, tanda kutip, serta pemisah tanpa lebar, masing-masing dengan namanya. Klik dua kali salah satunya untuk memasukkannya.

**Beri simbol tombol pintas.** Pilih simbol atau karakter khusus, klik **Tombol Pintas**, tekan tombol yang Anda inginkan, misalnya **Ctrl+Alt+Shift+J**, lalu klik **OK**. Tombol tersebut kemudian memasukkan simbol itu, sama seperti kotak tersebut. Biarkan tombol kosong dan klik **OK** untuk menghapusnya. JeffCrunch akan memberi tahu Anda jika perintah lain sudah menggunakan tombol tersebut. Simbol menjadi sebuah perintah, sehingga juga tercantum di **Berkas > Opsi > Sesuaikan > Papan Ketik**, tempat Anda dapat mengubah tombolnya (lihat [Pintasan papan ketik](keyboard)).

## Buku kerja baru

Di **Berkas > Opsi > Buku Kerja Baru**, pilih font, ukuran font, dan jumlah lembar yang dimiliki setiap buku kerja baru di awal. Buku kerja yang sudah ada tidak diubah.
