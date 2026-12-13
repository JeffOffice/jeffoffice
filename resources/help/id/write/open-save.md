# Buka, simpan, cetak, dan ekspor
<!-- keywords: font dalam berkas, font tersemat, font hilang, e-book, ebook, epub, e-reader, bab, daftar isi, halaman web, html, simpan sebagai halaman web, halaman web tersaring, email, eml, penanda, penanda pdf, shift+f5, pengeditan terakhir, tempat terakhir berhenti, templat bawaan, galeri, surat, surat lamaran, surat bisnis, cv, riwayat hidup, faktur, agenda rapat, catatan rapat, selebaran, laporan, ringkasan, naskah, buletin, buka, simpan, simpan sebagai, docx, doc, dot, odt, opendocument, rtf, berkas lama, templat, dotx, terbaru, sematkan, baru, tutup, cetak, pdf, ekspor, pulihkan, pemulihan otomatis, belum disimpan, macet, layar file, format berkas, simpan salinan, hanya baca, read only, buka sebagai salinan, jendela baru, salinan cadangan, templat saya, simpan sebagai templat, ott, perbaiki, buka dan perbaiki, rusak, sandi, enkripsi, lindungi dengan sandi -->

Klik **File** di kiri atas untuk melihat layar File. Layar ini memiliki halaman Baru, Buka, Cetak, dan Ekspor, serta perintah Simpan dan Simpan Sebagai. Tekan **Esc** untuk kembali ke dokumen Anda.

## Memulai dokumen baru

Tekan **Ctrl+N**, atau klik **File > Baru** lalu **Dokumen Kosong**. Dokumen baru akan terbuka di jendelanya sendiri. Jika jendela yang Anda gunakan kosong dan belum pernah disimpan, dokumen baru akan menggantikannya.

## Membuka dokumen

Tekan **Ctrl+O**, atau klik **File > Buka**. Klik **Telusuri** untuk memilih berkas. JeffWrite dapat membuka jenis berkas berikut:

- **.docx** adalah dokumen.
- **.dotx** adalah templat. Templat dibuka sebagai dokumen baru yang dibuat darinya, sehingga templat itu sendiri tetap utuh.
- **.docm** dan **.dotm** adalah dokumen dan templat yang dapat memuat **makro**, yaitu program kecil yang menyertai sebuah berkas. JeffWrite tidak pernah menjalankannya. Makro disimpan seperti semula saat Anda menyimpan sebagai .docm atau .dotm. Jika Anda menyimpan sebagai .docx atau .odt, makro tidak disertakan, dan JeffWrite akan memberi tahu Anda.
- **.txt** adalah teks polos, hanya berisi kata-kata. Saat Anda membukanya, JeffWrite langsung membacanya jika berupa ASCII atau Unicode biasa. Jika tidak, JeffWrite menanyakan **pengodean** yang akan digunakan untuk membacanya dan menampilkan beberapa baris pertama, sehingga Anda dapat melihat apakah hurufnya sudah benar. Pengodean adalah cara berkas menyimpan huruf, misalnya UTF-8 atau Windows 1252. Saat Anda menyimpan sebagai .txt, Anda memilih pengodean dan akhir baris, dan berkas hanya menyimpan kata-katanya: tanpa font, gambar, atau garis tabel.
- **.html** dan **.htm** adalah halaman web. JeffWrite membaca kata-kata, judul, huruf tebal, huruf miring, garis bawah, warna, daftar, dan tabel. Poin dan nomor daftar akan masuk sebagai tanda yang diketik, sedangkan gambar dan tautan dihilangkan. JeffWrite tidak pernah mengambil apa pun dari internet dan mengabaikan skrip. Halaman web tidak pernah ditimpa: **Simpan** akan meminta nama baru dan menyimpan berkas .docx. Untuk membuat halaman web, lihat **Simpan sebagai halaman web** di bawah.
- **.doc** dan **.dot** adalah jenis dokumen dan templat yang lebih lama. JeffWrite dapat membacanya, dan apa pun yang Anda lakukan padanya akan disimpan sebagai berkas .docx baru.
- **.odt**, **.ott**, dan **.fodt** adalah berkas OpenDocument. JeffWrite dapat membaca ketiganya. Ia menyimpan berkas .odt, dan menyimpan perubahan pada berkas .ott atau .fodt sebagai berkas .odt baru. Lihat [Buka dan simpan berkas OpenDocument](open-odt).
- **.rtf** adalah Rich Text Format. JeffWrite dapat membaca dan menyimpannya. Lihat [Buka berkas RTF](open-rtf).

Halaman **Buka** juga mencantumkan dokumen yang baru saja Anda buka atau simpan. Klik salah satunya untuk membukanya. Klik kanan pada salah satunya untuk menyematkannya di bagian atas daftar, atau menghapusnya dari daftar.

Jika sebuah berkas memiliki bagian yang belum dapat diedit JeffWrite, seperti tata letak tabel atau header, bagian tersebut tetap dipertahankan. Lihat [Selamat datang di JeffWrite](start). Jika sebagian berkas sama sekali tidak dapat dibaca, JeffWrite akan memberi tahu apa yang ditinggalkan. Setelah itu, JeffWrite tidak akan menimpa berkas tersebut: **Simpan** akan meminta nama baru, sehingga berkas asli tetap menyimpan bagian yang hilang pada salinan.

## Menyimpan dokumen

Tekan **Ctrl+S** untuk menyimpan. Saat pertama kali, JeffWrite meminta nama. **Simpan Sebagai** (F12) menyimpan salinan dengan nama baru. Pilih **Templat (*.dotx)** untuk menyimpan templat, **Dokumen Berpenyimpanan Makro (*.docm)** untuk mempertahankan makro, **Teks Polos (*.txt)** untuk hanya kata-kata, atau **Rich Text Format (*.rtf)** untuk berkas yang dapat dibaca program lain. Berkas yang berasal dari jenis berkas lama selalu disimpan dengan nama baru, sehingga berkas lama tidak pernah tertimpa.

## Menyimpan salinan

Klik **File > Simpan Salinan**. Pilih nama. JeffWrite menulis dokumen ke berkas tersebut, dan Anda tetap bekerja di dokumen yang sebelumnya terbuka. Nama dan perubahan yang belum disimpan tetap seperti semula. Ini berguna ketika Anda ingin mengirim satu versi kepada seseorang dan tetap melanjutkan penulisan.

## Menyimpan salinan cadangan

Klik **File > Opsi**, lalu pada halaman **Umum** aktifkan **Selalu buat salinan cadangan**. Setiap kali Anda menyimpan, JeffWrite terlebih dahulu menyalin berkas lama ke berkas yang namanya diawali "Cadangan dari" diikuti nama berkas, di folder yang sama. Jika salinan tidak dapat dibuat, JeffWrite akan menanyakan apakah tetap menyimpan tanpa cadangan. Jawabannya Tidak kecuali Anda memilih Ya, dan berkas tetap seperti semula. Dengan begitu Anda dapat kembali ke versi tersimpan terakhir.

## Menyimpan sebagai templat

Templat adalah dokumen yang Anda gunakan sebagai titik awal. Klik **File > Simpan sebagai Templat**, lalu ketik nama. Templat masuk ke **Templat Saya**, dan dokumen yang sedang Anda tulis tidak berubah. Di **Simpan Sebagai**, Anda juga dapat memilih **Templat (*.dotx)** atau **Templat OpenDocument Text (*.ott)** untuk menyimpan berkas templat di lokasi yang Anda inginkan.

Untuk memulai dokumen baru dari templat, klik **File > Baru**. Templat Anda tercantum di bawah **Templat Saya**. Klik salah satunya. Dokumen baru akan terbuka dengan teks dan gaya dari templat tersebut. Untuk menghapus templat dari daftar, klik kanan padanya lalu pilih **Hapus dari Templat Saya**.

## Cara lain membuka berkas

Pada halaman **Buka**, klik **Cara Lain untuk Membuka**. Anda juga dapat mengklik kanan nama pada daftar Terbaru. Setiap cara meminta berkas, atau menggunakan berkas yang Anda klik:

- **Buka Hanya-Baca** membuka berkas hanya untuk dibaca. Anda dapat melihat, menggulir, mencari, dan menyalin, tetapi tidak dapat mengubah apa pun. Bilah judul bertuliskan "Hanya Baca". Jika Anda menekan **Simpan**, JeffWrite akan meminta nama baru, sehingga berkas yang Anda buka tidak berubah.
- **Bilah di bagian atas berkas yang dibuka hanya untuk dibaca** menjelaskan alasannya dalam satu kalimat, beserta langkah berikutnya. Bilah ini dimulai dengan **Hanya Baca** dan memiliki tombol **Simpan Salinan**. Kalimatnya salah satu dari berikut:
  - "Anda membuka berkas ini dengan Buka Hanya-Baca. Untuk membuat perubahan, gunakan Simpan Salinan."
  - "Berkas ini berasal dari internet atau komputer lain. Jika Anda mempercayainya, pilih Aktifkan Pengeditan." Bilah ini juga memiliki tombol **Aktifkan Pengeditan**.
  - "Penulis menandai berkas ini sebagai final. Untuk membuat perubahan, buka File, Info, lalu pilih Ditandai sebagai Final."
  - "Berkas ini diatur untuk selalu dibuka hanya-baca. Untuk membuat perubahan, buka File, Info, lalu pilih Selalu Dibuka sebagai Baca-Saja."
  - "Berkas ini dilindungi dari perubahan. Untuk membuat perubahan, buka Tinjau, Batasi Pengeditan, lalu pilih Hentikan Proteksi." Anda mungkin memerlukan kata sandi.
  - "Berkas ini tidak dapat diubah di sini. Untuk membuat perubahan, gunakan Simpan Salinan."
- **Buka sebagai Salinan** membuka dokumen baru dengan teks berkas tersebut. Dokumen ini tidak memiliki berkas sendiri, sehingga **Simpan** akan menanyakan lokasi penyimpanannya. Berkas yang Anda buka tidak pernah diubah.
- **Buka di Jendela Baru** membuka berkas di jendela tersendiri, meskipun jendela yang sedang Anda gunakan kosong.
- **Buka dan Perbaiki** untuk berkas .docx atau .doc yang rusak, misalnya berkas yang terpotong saat disalin. Lihat di bawah.

## Buka dan Perbaiki

Kadang berkas .docx atau .doc menjadi rusak. Penyalinan berhenti di tengah jalan, atau disk mengalami kesalahan. Berkas .docx adalah kumpulan bagian-bagian kecil, seperti teks, gaya, dan gambar. **Buka dan Perbaiki** membaca setiap bagian yang dapat dibaca. Bagian yang terhenti di tengah dipertahankan sampai tempat ia berhenti. Bagian yang tidak dapat dibaca ditinggalkan. Jika daftar bagian atau tautan di antaranya hilang, JeffWrite membuatnya kembali.

Berkas .doc lama adalah satu pembungkus besar yang berisi beberapa aliran data. Satu aliran menyimpan teks, dan aliran lain menyimpan tabel yang menunjukkan letak setiap potongan teks serta tampilannya. Jika pembungkus terpotong atau daftarnya rusak, **Buka dan Perbaiki** menemukan aliran tersebut berdasarkan isinya dan memulihkan sebanyak mungkin. Jika daftar yang menyatakan bagaimana potongan-potongan itu tersambung rusak, program mengambil setiap potongan dengan mengikuti potongan sebelumnya, dan menampilkan apa yang ditemukan di sana. Teks itu mungkin berasal dari salinan lama dokumen atau dari bagian lain berkas, sehingga pesan akan menyebutkan paragraf tempat teks itu dimulai dan meminta Anda membandingkannya dengan cadangan jika Anda memilikinya. Jika tebakan itu berada sebelum teks, pesan akan menyatakan bahwa seluruh dokumen disusun ulang, dan jika berada setelah teks, pesan akan menyatakan bahwa pemformatannya yang disusun ulang. Jika gambar tidak dapat dipulihkan sepenuhnya, pesan akan menyebutkannya. Jika tabel hilang, teks dipertahankan sebagai paragraf biasa, tanpa gaya, daftar, tabel, atau gambar. Berkas .doc yang memiliki sandi tidak dapat diperbaiki.

Dokumen yang sudah diperbaiki akan terbuka sebagai salinan dengan nama seperti "Surat yang diperbaiki". Sebuah pesan memberi tahu apa yang dipertahankan hingga bagian yang terputus, dan apa yang ditinggalkan. Berkas yang rusak tidak diubah. Simpan salinan yang sudah diperbaiki dengan nama tersendiri, dan periksa kembali sebelum Anda mempercayainya.

## Mendapatkan kembali pekerjaan yang belum disimpan

JeffWrite menyimpan salinan cadangan pekerjaan yang belum disimpan setiap beberapa menit, sebagai berkas di foldernya sendiri. Jika program tertutup secara tidak terduga, ia akan menawarkan salinan tersebut saat Anda memulainya kembali. Klik **File > Buka > Pulihkan Pekerjaan yang Belum Disimpan** untuk melihatnya nanti. Anda dapat memilih mana yang akan dibuka, dan menyimpan masing-masing di lokasi yang Anda inginkan.

## Memulai dari templat

**File > Baru** menampilkan **Dokumen Kosong** serta sejumlah templat bawaan JeffWrite, dikelompokkan berdasarkan jenisnya: surat (surat pribadi, surat lamaran, dan surat bisnis), laporan (laporan, laporan dengan halaman sampul dan daftar isi, serta ringkasan), naskah, publikasi (buletin dan selebaran), riwayat hidup (satu versi klasik dan satu dengan kolom samping), serta dokumen bisnis (faktur, agenda rapat, dan catatan rapat). Arahkan kursor ke gambar untuk melihat kegunaan templat. Setiap gambar adalah halaman pertama dokumen yang akan Anda dapatkan. **Templat** adalah dokumen yang sudah diatur sebelumnya, lengkap dengan gaya, margin, dan contoh kata. Klik salah satunya, lalu ganti contoh kata dengan kata Anda sendiri. Templat yang Anda simpan sendiri tercantum di bawah **Templat Saya**.

## Lanjutkan dari tempat Anda berhenti

JeffWrite mengingat posisi kursor saat Anda menyimpan atau menutup berkas. Saat Anda membuka berkas itu lagi, kursor langsung berada di sana. Tekan **Shift+F5** untuk melompat ke tempat terakhir Anda mengedit. Setiap penekanan berpindah ke tempat sebelumnya: tiga tempat terakhir, lalu kembali ke yang pertama.

## Menyimpan sebagai .odt

Berkas .odt tidak dapat memuat semua yang dapat dimuat berkas .docx. Saat Anda menyimpan sebagai .odt, JeffWrite terlebih dahulu mendaftar apa saja yang akan hilang, dan memberi Anda pilihan untuk menyimpan sebagai berkas .docx. Lihat [Info](info).

## Mencetak

Tekan **Ctrl+P**, atau klik **File > Cetak**. Pilih printer, jumlah salinan, dan halaman, lihat setiap halaman di pratinjau, lalu klik **Cetak**. Lihat [Cetak](print).

## Membuat PDF

Klik **File > Ekspor > Ekspor ke PDF**. PDF memuat judul, penulis, subjek, dan kata kunci dokumen dari **File > Info** (jika **Sertakan properti dokumen** diaktifkan), tanggal pembuatannya, serta JeffWrite sebagai program pembuatnya. Penulis, dan judul yang dibuat dari nama berkas, tidak disertakan jika informasi pribadi dihapus. Setiap properti tersebut dipertahankan utuh hingga 4.000 karakter. Centang **Buka PDF setelah disimpan** agar berkas dibuka di program PDF komputer Anda saat disimpan. Pilihan ini nonaktif sampai Anda mencentangnya. Jika komputer Anda tidak dapat membuka berkas, bilah status akan memberi tahu (berkas tetap disimpan). Pilih halaman yang akan disertakan: semua, halaman saat ini, atau rentang seperti 1-3, 5 (p2s3 dan s3 juga berlaku di sini). Kemudian pilih cara pembuatannya:

- **Optimalkan untuk** memiliki **Standar**, yang mempertahankan gambar Anda seperti aslinya, dan **Ukuran minimum**, yang membuat setiap gambar berresolusi paling tinggi 150 piksel per inci sehingga berkasnya lebih kecil. Gunakan Ukuran minimum untuk PDF yang akan Anda unggah ke halaman web atau kirim lewat email.
- **Sertakan properti dokumen** memasukkan judul, penulis, subjek, dan kata kunci dokumen ke dalam PDF.
- **Buat penanda dari judul** menjadikan setiap judul sebagai **penanda**, yaitu entri dalam daftar yang ditampilkan pembaca PDF di samping halaman. Klik penanda untuk melompat ke halamannya.
- **Tag struktur dokumen untuk aksesibilitas** memberi tag pada judul, paragraf, daftar, tabel (beserta baris judulnya), dan gambar (beserta teks alternatifnya), serta menandai bahasanya, sehingga pembaca layar membacakan PDF secara berurutan.

Kemudian pilih nama. PDF tampak sama di setiap komputer, karena font-nya tersimpan di dalam berkas. PDF yang dibuat **Cetak** saat Anda memilih printer PDF juga memiliki penanda dan tag. Jika beberapa halaman dicetak pada satu lembar, setiap penanda dan setiap tautan mengarah ke lembar yang memuat halamannya, dan halaman pada satu lembar dibaca sesuai urutan letaknya di lembar: dari kiri ke kanan, lalu dari atas ke bawah.

## Menyimpan sebagai halaman web

Klik **File > Ekspor** dan pilih salah satu dari dua jenis halaman web. **Halaman web** adalah berkas yang dapat dibuka di peramban web mana pun.

- **Simpan sebagai Halaman Web** membuat satu berkas .html yang memuat kata-kata, tampilannya, dan gambar Anda. Anda dapat mengirim berkas tunggal itu saja. Tampilan yang dipertahankan meliputi font, ukuran, warna, sorotan, huruf tebal, huruf miring, garis bawah, perataan, dan jarak di sekitar paragraf.
- **Simpan sebagai Halaman Web Tersaring** membuat berkas .html kecil yang hanya berisi struktur: judul, huruf tebal dan miring, daftar, tabel, tautan, dan gambar. Berkas ini tidak memiliki font, ukuran, atau warna, sehingga Anda dapat memberinya tampilan sendiri nanti.

Keduanya mempertahankan judul, daftar berpoin dan bernomor, tabel dengan sel yang digabungkan, tautan, dan gambar. Teks tersembunyi, kata-kata yang dihapus oleh perubahan yang dilacak, komentar, header, footer, dan catatan tidak disertakan. Tautan yang akan menjalankan program atau skrip disimpan sebagai kata-kata biasa.

## Menyimpan sebagai e-book

**E-book** adalah buku yang dibaca di e-reader, ponsel, atau tablet. Berkasnya berformat **EPUB**. Kata-kata menyesuaikan diri dengan layar apa pun, sehingga pembaca dapat memperbesar atau memperkecil huruf.

1. Klik **File > Ekspor > Simpan sebagai E-book (EPUB)**.
2. Periksa **Judul** dan **Penulis**. Keduanya diambil dari judul dan penulis dalam properti dokumen (**File > Info**). Anda dapat mengubahnya untuk buku ini saja.
3. Aktifkan **Gunakan gambar pertama sebagai sampul** jika Anda ingin gambar pertama dalam dokumen menjadi sampul. Tanpa pilihan ini, buku tidak memiliki sampul.
4. Klik **OK**, lalu pilih lokasi penyimpanan berkas.

Cara buku ini dibuat:

- Setiap **Judul 1** memulai bab baru. Kata-kata sebelum Judul 1 pertama menjadi bab tersendiri.
- Daftar **isi** menampilkan setiap Judul 1, Judul 2, dan Judul 3, dan pembaca dapat melompat ke masing-masing. Judul yang lebih kecil ada di dalam buku tetapi tidak di daftar isi.
- Gambar dan tabel tetap berada di tempat yang Anda tentukan. Teks alternatif gambar ikut bersamanya, sehingga pembaca layar dapat menyebutkan apa yang ditampilkannya.
- Catatan kaki dan catatan akhir ditempatkan di akhir bab tempat mereka berada. Setiap catatan memiliki tautan kembali ke posisinya dalam teks, dan setiap nomor dalam teks merupakan tautan ke catatannya.

Buku dibatasi agar berkas yang rusak tidak menghasilkan buku yang sangat besar: hingga 500 bab, 4.000 baris dalam daftar isi, 1.000 gambar (tidak ada yang lebih dari 32 MB), dan 20.000 catatan. Apa pun yang melebihi batas akan tetap berada di bab terakhir, atau menjadi kata-kata biasa, dan kata-kata Anda tidak pernah dihilangkan: gambar yang melebihi batas diganti teks alternatifnya, dan catatan yang melebihi batas tidak memiliki tampilan. Gambar yang tidak dapat ditampilkan pembaca (metafile, bitmap, atau TIFF) diubah menjadi PNG. Mengekspor dokumen tersimpan yang sama lagi akan menghasilkan buku yang sama, sehingga pembaca tetap pada posisinya.

## Melindungi PDF dengan kata sandi

Pada kotak **Ekspor ke PDF**, klik **Enkripsi dengan kata sandi…**. Ketik kata sandi dua kali. Siapa pun yang membuka PDF harus mengetikkan kata sandi tersebut. Kata sandi benar-benar melindungi berkas: halamannya diacak dengan enkripsi kuat (AES-256), dan tidak seorang pun dapat membacanya tanpa kata sandi itu.

Anda juga dapat mencentang **Batasi pencetakan, penyalinan, dan pengeditan**, memberikan kata sandi kedua, dan memilih apa saja yang diizinkan. Batasan itu hanya berupa permintaan. Sebagian besar pembaca PDF mematuhinya, tetapi batasan itu tidak menghentikan orang yang ingin melewatinya, jadi jangan mengandalkannya untuk menjaga kerahasiaan berkas.

Kata sandi yang lupa tidak dapat dipulihkan, jadi simpanlah di tempat yang aman. Kata sandi hanya digunakan untuk PDF itu dan tidak pernah disimpan. Kotak ini menonaktifkan **PDF/A** selama kata sandi diatur, karena berkas PDF/A tidak dapat memilikinya.

## Membuat PDF/A

Pada kotak **Ekspor ke PDF**, centang **PDF/A, untuk disimpan dalam jangka panjang**. Berkas PDF/A (PDF/A-1b) memuat setiap font yang digunakan, memberi nama pada warnanya, dan mengikuti standar yang dibuat untuk menyimpan berkas selama bertahun-tahun. Berkas ini dapat diberi tag untuk pembaca layar, tetapi tidak dapat memiliki kata sandi.

## Membuat email

Klik **File > Ekspor > Buat Email** untuk membuat berkas pesan (.eml). Tidak ada yang dikirim. Anda memilih apa yang masuk ke dalam pesan: dokumennya, dokumen sebagai PDF, atau halaman yang ditampilkan sebagai gambar di dalam pesan (30 halaman pertama). Buka berkas itu di program email Anda, tambahkan tujuannya, lalu kirim. Untuk PDF, Anda dapat mengklik **Enkripsi dengan kata sandi…** di kotak tersebut; sampaikan kata sandinya kepada penerima dengan cara lain, bukan di dalam pesan.

## Font dalam berkas

Berkas .docx dapat memuat font tempat teksnya diatur, sehingga dokumen tampak seperti yang dibuat penulisnya, bahkan di komputer yang tidak memiliki font tersebut. JeffWrite membacanya saat membuka berkas. Font itu hanya dipakai untuk dokumen tersebut selama dokumen terbuka. Font tidak pernah dipasang di komputer Anda, tidak dapat dilihat dokumen atau program lain, dan hilang saat Anda menutup dokumen. Font yang dimuat berkas tidak dihitung sebagai font yang hilang.

JeffWrite tidak menggunakan font yang lisensi pembuatnya melarang untuk disematkan, font yang rusak, atau font di luar 64 pertama dalam satu berkas. Jika itu terjadi, pesan yang muncul saat Anda membuka berkas akan menyebutkannya, dan teks ditampilkan dengan font yang mirip. Berkas tetap menyimpan font-nya seperti semula saat Anda menyimpannya.

Untuk memasukkan font yang digunakan teks Anda ke dalam berkas yang Anda simpan, klik **File > Opsi**, buka halaman **Simpan**, lalu aktifkan **Simpan font dalam berkas**. Pilihan ini awalnya nonaktif. Saat menyimpan berkas .docx, JeffWrite kemudian memasukkan font yang disertakan bersama program dan digunakan teks, dalam setiap gaya yang dipakai dokumen. Font yang lisensinya tidak mengizinkan tidak pernah dimasukkan, dan jika ada font yang dilewati, pesan setelah penyimpanan akan menyebutkan namanya. Ukuran berkas akan bertambah, dan paling banyak 64 font serta 256 MB dapat dimasukkan dalam satu berkas.

## Terkait

- [Selamat datang di JeffWrite](start)
- [Cetak](print)
- [Gunakan JeffWrite dengan keyboard](keyboard)
