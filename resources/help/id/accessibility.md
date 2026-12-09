# Pembaca layar, kontras tinggi, dan teks alternatif
<!-- keywords: aksesibilitas, pembaca layar, narator, tunanetra, penglihatan lemah, kontras tinggi, mode gelap, tema gelap, garis fokus, teks alternatif, deskripsi gambar, zoom, perbesar, hanya keyboard, keyboard saja -->

JeffPub dirancang agar orang yang menggunakan pembaca layar, keyboard, atau warna kontras tinggi tetap dapat menggunakannya.

## Pembaca layar

**Pembaca layar** adalah program yang membacakan isi layar. JeffPub bekerja dengan pembaca layar seperti Narrator di Windows. Setiap kontrol memiliki nama dan deskripsi. Ini mencakup tab, tombol, galeri, dan tombol warna pada pita, daftar Halaman, halaman, panel tugas, dan bilah status.

Di setiap kotak dialog, setiap kotak, daftar, dan tombol juga memiliki nama: kotak yang diberi label di sampingnya atau di atasnya dinamai menurut label tersebut, dan tombol yang hanya berupa gambar dinamai menurut tipnya. JeffWrite, JeffCrunch, dan JeffDeck memberi nama kontrol mereka dengan cara yang sama. Daftar tarik-turun yang hanya menampilkan simbol, seperti tanda perbandingan, dibacakan menurut simbolnya.

Objek pada halaman juga dibacakan. Pada halaman, tekan **Tab** untuk memilih objek berikutnya: pembaca layar menyebutkan jenisnya dan isinya, misalnya "Kotak teks: Obral musim semi" atau "Gambar: sebuah lumbung merah", lalu posisi dan ukurannya. Gambar tanpa teks alternatif dibacakan sebagai "Gambar, tanpa teks alternatif", sehingga Anda tahu mana yang masih perlu diberi teks alternatif. Tekan **Enter** untuk mengetik di dalam kotak teks; pembaca layar kemudian dapat membacakan teksnya, baris atau kata tempat kursor berada, dan apa pun yang Anda pilih.

- Daftar Halaman membacakan setiap halaman sebagai "Halaman 1", "Halaman 2", dan seterusnya. Jika Anda memberi nama pada sebuah halaman, nama itu mengikuti, misalnya "Halaman 3, Sampul".
- Area halaman disebut "Halaman". Deskripsinya memberi tahu tombol yang dipakai: Tab memilih objek berikutnya, tombol panah memindahkannya, Enter mengedit teksnya, dan Delete menghapusnya.
- Tab dibacakan sebagai tab pita. Tab yang muncul saat Anda memilih sesuatu juga menyebut grup-nya, misalnya Alat Gambar.

## Menggunakan keyboard

Anda dapat mencapai pita, daftar Halaman, dan objek pada halaman hanya dengan keyboard. Tekan F6 untuk berpindah di antara pita, daftar Halaman, dan halaman. Tekan Alt untuk melihat KeyTip. Garis berwarna menunjukkan kontrol mana yang sedang difokus. Lihat [Menggunakan JeffPub dengan keyboard](keyboard).

## Mengubah warna

- **Gelap atau terang**: klik **Berkas > Opsi**, lalu pada tab **Umum**, atur **Tema** ke **Terang**, **Gelap**, atau **Gunakan pengaturan sistem**. Perubahan langsung berlaku.
- **Kontras tinggi**: di Windows, saat Anda mengaktifkan tema kontras tinggi, JeffPub mengikutinya. JeffPub memakai warna yang dipilih Windows, dan ikut berubah ketika tema tersebut diaktifkan atau dinonaktifkan.

## Membuat gambar lebih mudah dipahami

**Teks alternatif** (alternative text) adalah deskripsi singkat tentang gambar atau objek lain. Pembaca layar membacakannya. JeffPub juga menyertakannya saat Anda menyimpan halaman web dan e-book.

1. Klik kanan gambar atau objek.
2. Klik **Format Objek…**.
3. Klik tab **Teks Alternatif**.
4. Ketik deskripsi pada kotak **Teks alternatif**.
5. Klik **OK**.

Sebutkan apa yang ditampilkan gambar, dalam beberapa kata, misalnya "Dua anak menanam pohon". Ikon dan kode batang yang Anda sisipkan otomatis mendapat teks alternatif.

## Memeriksa halaman

Klik **Tinjau > Periksa Aksesibilitas** untuk membuat daftar hal yang mungkin sulit digunakan oleh sebagian orang. Selain gambar dan bentuk tanpa teks alternatif, pemeriksa menemukan empat hal lainnya.

- **Teks yang sulit dibaca.** Teks memerlukan *kontras* yang cukup dengan latar di belakangnya: isian kotak tempatnya, atau warna halaman jika kotak tersebut tidak berisi. Pemeriksa menghitung kontras sebagai perbandingan. Rasio 4,5 banding 1 cukup untuk teks biasa, dan 3 banding 1 cukup untuk teks besar (18 poin atau lebih, atau 14 poin atau lebih jika tebal). Misalnya, abu-abu #777777 di atas putih memiliki rasio 4,48 banding 1, sedikit di bawah batas, sedangkan #767676 memiliki rasio 4,54 banding 1. Pilih warna teks yang lebih gelap atau latar yang lebih terang. Jika teks berada di atas gambar, pemeriksa tidak dapat menilainya, sehingga ia menambahkan tips untuk memeriksa kontrasnya dengan mata.
- **Objek dibaca dalam urutan yang berbeda.** Pembaca layar dan PDF bertag membacakan objek halaman dari tumpukan paling belakang ke paling depan. Jika urutan itu tidak dari atas ke bawah, lalu dari kiri ke kanan, pemeriksa mendaftar objek yang tidak sesuai posisinya sebagai tips. Klik **Urutan Baca** untuk melihat objek sesuai urutan dibacanya. Pilih satu objek lalu klik **Baca Lebih Awal** atau **Baca Lebih Akhir**, atau seret objek tersebut. Setiap pemindahan adalah satu langkah Urungkan, dan juga mengubah objek mana yang berada di depan.
- **Tabel tanpa baris header.** Pembaca layar menggunakan baris pertama tabel untuk menamai kolomnya. Tabel yang baris pertamanya tidak ditandai sebagai baris header didaftar sebagai peringatan. Klik masalah tersebut, lalu klik **Gunakan baris pertama sebagai header** untuk mengaktifkan baris header. Ini adalah satu langkah Urungkan.
- **Tabel dengan sel gabungan.** Pembaca layar dapat kehilangan posisinya di dalam tabel saat sel digabungkan, sehingga tabel dengan sel gabungan didaftar sebagai peringatan. Jadikan setiap sel tabel utuh: pisahkan sel yang digabungkan, atau gunakan dua tabel.
- **Tautan yang tidak menjelaskan tujuannya.** Pembaca layar dapat membacakan tautan pada halaman sebagai daftar, sehingga kata-kata setiap tautan sebaiknya menyebut halaman yang dibukanya. Tautan yang teksnya berupa alamatnya sendiri, hanya "di sini", "klik di sini", "baca selengkapnya", atau kata serupa, atau kosong, didaftar sebagai peringatan. Ubah teksnya, misalnya "Laporan tahunan kami" alih-alih "klik di sini". 50 pertama didaftar satu per satu, dan sisanya dihitung dalam satu baris.

## Memperbesar halaman

Perbesar tampilan untuk membaca teks kecil. Gunakan kontrol **Zoom** di bilah status, tahan Ctrl lalu putar roda mouse, atau pilih ukuran pada kotak **Zoom** di tab **Tampilan**. Penggeser zoom berkisar dari sekitar 10% hingga 1600%.

## Terkait

- [Menggunakan JeffPub dengan keyboard](keyboard)
- [Menambahkan dan menyesuaikan gambar](pictures)
- [Mengubah pengaturan JeffPub](options)
- [Menyimpan sebagai gambar, halaman web, atau e-book](export)
