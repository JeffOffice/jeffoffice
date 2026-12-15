# Menambahkan dan menyesuaikan gambar
<!-- keywords: efek gambar, bayangan, pantulan, cahaya, tepi lembut, bevel, rotasi 3-D, atur ulang gambar dan ukuran, foto, citra, sisipkan gambar, potong, clip art, halaman PDF, jpg, png, svg, ubah warna, teks alternatif, keterangan, placeholder, pengelola grafis, gambar daring, tautkan ke berkas, gambar tertaut, sisipkan dan tautkan, sematkan, gambar hilang, tautkan ulang, gambar, pictures, sisipkan gambar, tautan gambar, tata letak gambar -->

Gambar berada di dalam sebuah bingkai. Anda dapat memotong gambar, serta memindahkan atau mengubah ukuran bingkainya.

## Menyisipkan gambar dari berkas

1. Klik **Sisipkan > Ilustrasi > Gambar**.
2. Di jendela **Sisipkan Gambar**, pilih sebuah berkas. JeffPub membuka berkas PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO, dan PDF.
3. Pilih **Sisipkan**, **Tautkan ke Berkas**, atau **Sisipkan dan Tautkan** di kotak **Sisipkan sebagai**, yang berada bersama daftar berkas dan dapat dijangkau dengan tombol Tab. **Sisipkan** dipilih setiap kali jendela dibuka. Lihat "Menautkan gambar ke berkasnya" di bawah.
4. Klik **Buka**.

Gambar akan muncul di tengah halaman. Anda juga dapat menyeret berkas gambar ke halaman, dan cara ini selalu menggunakan **Sisipkan**.

JeffPub membaca berkas gambar hingga 256 MB. Berkas yang lebih besar akan ditolak, begitu pula berkas kosong atau apa pun yang bukan berkas biasa di disk, seperti perangkat atau pipa. Pesannya menyatakan bahwa JeffPub tidak dapat membacanya sebagai gambar.

Jika Anda memilih beberapa gambar sekaligus, gambar tersebut akan berjajar sebagai miniatur di area coret-coret, yaitu ruang abu-abu di sebelah halaman. Seret gambar yang Anda inginkan ke halaman.

Jika sebuah PDF memiliki lebih dari satu halaman, jendela **Sisipkan Halaman PDF** menampilkan setiap halaman. Pilih satu halaman lalu klik **OK**.

Gambar SVG atau halaman PDF yang membutuhkan waktu lebih dari beberapa detik untuk digambar JeffPub, misalnya yang memiliki sangat banyak bayangan lembut atau lapisan transparan, tidak akan digambar. Sebagai gantinya muncul kotak abu-abu dengan tulisan "This picture is too complex to draw.", baik saat dicetak maupun dalam berkas hasil ekspor, dan JeffPub menyatakannya sekali di bilah status. Gambarnya sendiri tidak hilang: gambar tetap berada di publikasi, dan menyimpan akan mempertahankannya persis seperti semula. Gambar yang membutuhkan waktu lama tetapi berhasil digambar akan disimpan setelah digambar, sehingga menampilkannya lagi lebih cepat. Design Checker mencantumkan setiap gambar tersebut ("A picture is too complex to draw and will print as a gray box."), dan sebelum mencetak atau mengekspor, JeffPub meminta konfirmasi sekali dengan menyebutkan jumlahnya, sehingga Anda dapat membatalkan atau melanjutkan. Pada bingkai yang terlalu kecil untuk teksnya, hanya tanda gambar yang tampak. Foto JPEG yang membutuhkan waktu jauh lebih lama untuk dibuka daripada foto biasa, karena disimpan dalam terlalu banyak lintasan (pindaian) atau sebagian besar berupa berkas yang sangat besar, diperlakukan dengan cara yang sama: disimpan apa adanya, tampil sebagai kotak abu-abu yang sama, dan tidak dibuka. Foto biasa jauh di bawah batas ini: foto 100 megapiksel yang disimpan dalam 10 lintasan dengan berkas 40 MB dapat dibuka, begitu pula foto 24 dan 50 megapiksel yang serupa (berkas paling lambat yang diloloskan terbuka dalam sekitar 3 detik). Foto di halaman PDF dihitung dengan cara yang sama: halaman yang memuat foto dengan jumlah lintasan seperti itu tidak akan digambar, dan tampil sebagai kotak abu-abu. Foto berwarna penuh lebih dari sekitar 100 megapiksel yang disimpan dalam beberapa lintasan membutuhkan lebih dari 1 GB memori untuk dibuka, sehingga juga tidak dibuka. Foto terbanyak yang kami uji menggunakan 14 lintasan, dan tidak satu pun ditolak.

## Menautkan gambar ke berkasnya

**Sisipkan** menempatkan salinan gambar di dalam publikasi. Salinan itu ikut ke mana pun publikasi dibawa, tetapi publikasi dengan banyak foto besar juga menjadi besar. Tautan menyimpan foto di berkasnya sendiri.

- **Sisipkan** menyalin gambar ke dalam publikasi. Ini adalah pilihan yang umum.
- **Tautkan ke Berkas** hanya menyimpan lokasi berkas dan pratinjau kecil, dengan sisi terpanjang paling besar 512 piksel. Gambar di halaman, dan saat dicetak, dalam PDF, atau e-book, diambil dari berkasnya dengan kualitas penuh. Jika berkas dipindahkan atau dihapus, halaman akan menampilkan pratinjau kecil.
- **Sisipkan dan Tautkan** melakukan keduanya. Publikasi menyimpan gambar utuh beserta tautannya. Saat Anda membuka publikasi dan berkasnya telah berubah, JeffPub membaca ulang berkas itu dan mengganti salinannya.

JeffPub mengingat lokasi lengkap berkas, dan juga letaknya relatif terhadap publikasi, misalnya "folder Foto di sebelahnya". Jika Anda memindahkan publikasi dan gambarnya bersama-sama, lokasi relatif yang akan dipakai, sehingga gambar dapat ditemukan kembali. Biarkan folder tetap seperti semula.

JeffPub membuka berkas gambar tertaut secara otomatis hanya jika berkas itu berada di folder publikasi atau di folder di dalamnya. Gambar yang ditautkan ke berkas di tempat lain menampilkan pratinjau yang tersimpan, buram, dan ditandai **Tidak diperbarui**, hingga Anda memilihnya lalu mengklik **Perbarui Tautan** di Pengelola Grafis. Dengan cara ini, publikasi yang dikirim seseorang kepada Anda tidak dapat mengakses komputer Anda. Agar gambar dimuat sendiri, simpan gambar di folder publikasi.

**Pengelola Grafis** menunjukkan apakah setiap gambar **Tersemat**, **Tertaut**, **Hilang**, **Diubah**, atau **Tidak diperbarui**, dan memiliki tombol untuk memperbarui tautan, mengarahkannya ke berkas lain, atau mengubahnya menjadi salinan. Lihat [Pengelola Grafis](graphics-manager).

Saat Anda menyimpan publikasi sebagai berkas `.pub`, membuat berkas Kemas dan Bawa, atau mengirimnya lewat email, JeffPub memasukkan setiap gambar tertaut ke dalam berkas secara utuh, sehingga tidak bergantung pada berkas yang tertinggal. Jika berkas tertaut hilang saat itu, atau gambarnya **Tidak diperbarui**, pratinjau kecilnya yang dimasukkan. Berkas `.pub` yang Anda buka tidak pernah memiliki tautan: gambarnya dimuat sebagai salinan.

## Menambahkan placeholder gambar

Placeholder adalah bingkai kosong yang menyediakan tempat untuk gambar. Klik **Sisipkan > Ilustrasi > Placeholder Gambar**, lalu klik dua kali bingkainya dan pilih berkas. Gambar akan memenuhi bingkai, dan bagian tepi yang menonjol disembunyikan. Placeholder kosong tidak akan tercetak.

## Mencari gambar gratis di internet

Klik **Sisipkan > Ilustrasi > Gambar Daring**. Panel **Gambar Daring** mencari dua pustaka gambar gratis dengan lisensi terbuka: Openverse, yang mencakup banyak koleksi, dan Wikimedia Commons, pustaka gambar Wikipedia.

1. Pilih sebuah pustaka, ketik yang Anda cari, misalnya "lumbung merah", lalu tekan Enter.
2. Klik sebuah gambar untuk melihat pembuatnya dan lisensinya. Lisensi adalah seperangkat aturan penggunaan gambar. Sebagian besar mengharuskan Anda mencantumkan nama pembuat.
3. Klik **Sisipkan**. JeffPub menempatkan gambar di halaman dan menggunakan judulnya sebagai teks alternatif. Jika **Tambahkan kredit di bawah gambar** dicentang, baris seperti "Lumbung merah" oleh Pat Lee, CC BY 2.0 akan muncul di bawahnya.

Kata pencarian Anda dikirim ke pustaka yang Anda pilih. Pastikan lisensi setiap gambar sesuai dengan cara Anda menggunakannya.

Satu pencarian menampilkan hingga 24 gambar. JeffPub hanya menggunakan alamat web aman (https) dari sebuah pustaka, dan tidak menyertakan gambar yang alamatnya tidak aman. Dari Wikimedia Commons, gambar yang lebarnya lebih dari 1.920 piksel diambil sebagai salinan selebar itu, bukan unggahan aslinya. Unduhan yang lebih dari 50 MB, atau yang berjalan terlalu lama, dihentikan, dan panel menyatakan bahwa gambar tidak dapat diunduh atau dimuat.

## Memotong gambar

Memotong berarti menyembunyikan tepi gambar.

1. Klik gambar, lalu klik **Format Gambar > Potong > Potong**.
2. Seret pegangan untuk menyembunyikan sebagian gambar. Seret gambar untuk menggeser posisinya di dalam bingkai.
3. Klik **Potong** lagi, atau tekan **Esc**.

Juga di grup **Potong**: **Rasio Aspek** memotong bingkai menjadi bentuk seperti persegi, 4 lebar kali 3 tinggi, atau 16 kali 9, dengan pusatnya tetap (gambar tetap berada di tempatnya di halaman). **Pas** menampilkan seluruh gambar di dalam bingkainya, **Isi** memenuhi bingkai, **Potong ke Bentuk** memangkas gambar menjadi bentuk seperti oval, dan **Hapus Potongan** menampilkan kembali seluruh gambar.

## Mengubah tampilan gambar

Pada tab **Format Gambar**, gunakan grup **Sesuaikan**:

- **Hapus Latar Belakang**: menghilangkan latar belakang gambar, misalnya dinding polos di belakang seseorang atau area putih di sekitar logo. Klik gambar, lalu klik **Hapus Latar Belakang**. JeffPub mencari warna di sepanjang tepi gambar dan memberi warna merah muda pada bagian yang tampak sebagai latar belakang. Jika hasilnya terlalu banyak atau terlalu sedikit yang dihapus, klik **Tandai Area untuk Dipertahankan** atau **Tandai Area untuk Dihapus** pada tab **Penghapusan Latar Belakang**, lalu seret di atas gambar; jika dua tanda bertemu, tanda yang Anda gambar terakhir yang berlaku. **Simpan Perubahan** (atau Enter) mengakhiri proses dan menyimpan hasilnya, sedangkan **Buang Semua Perubahan** (atau Esc) mengembalikan semuanya. Seluruh sesi ini adalah satu langkah untuk diurungkan. Gambar tidak pernah dipotong: klik **Hapus Latar Belakang** lagi untuk melanjutkan penandaan, atau **Atur Ulang Gambar** untuk mengembalikan seluruh gambar. Gambar yang sangat besar menampilkan kotak dengan **Batal** selama JeffPub bekerja. Gambar berupa gambar garis dan bentuk (SVG) serta gambar animasi tidak dapat dihapus latar belakangnya. Berkas .jpub menyimpan penghapusan ini sehingga dapat diedit kembali. **Atur Ulang Gambar** membatalkan penghapusan yang dibuat di sini; **Ganti Gambar** tidak tersedia saat Anda sedang menandai. Berpindah ke halaman lain, menghapus gambar, atau menyimpan akan mengakhiri Hapus Latar Belakang dan mempertahankan tanda yang sudah Anda buat. Berkas .pub dan PDF, halaman web, serta e-book hanya menyimpan gambar jadi, dan Periksa Kompatibilitas menyatakannya untuk .pub. Gambar jadi disimpan sesuai ukuran tampilannya, sehingga dapat terlihat kurang tajam jika diperbesar program lain, dan JeffPub membangunnya kembali dari gambar asli setiap kali Anda menyimpan di sini.
- **Koreksi**: pilih pasangan kecerahan dan kontras, dari minus 40 hingga plus 40 persen, atau **Pertajam** dan **Lembutkan** (masing-masing 25% dan 50% ke dua arah). **Format Objek…**, di bagian bawah menu, memiliki penggeser.
- **Ubah Warna** juga memiliki lima pilihan **Suhu**: nilai negatif lebih dingin dan lebih biru, nilai positif lebih hangat dan lebih merah.
- **Efek Artistik**: menampilkan contoh kecil gambar Anda dalam setiap efek (**Buram**, **Pensil Skala Abu-abu**, **Cahaya Tepi**, dan **Mosaik**). Pilih salah satu untuk menggunakannya, atau **Tanpa Efek Artistik** untuk menghapusnya. Setiap pilihan adalah satu langkah urung, dan **Atur Ulang Gambar** menghapusnya. Gambar aslinya tidak pernah berubah. Di berkas .pub, gambar jadi yang disimpan, dan **Periksa Kompatibilitas** menyatakan bahwa efek tidak dapat diubah di sana. Efek tidak menghapus gambar asli dari berkas: **Buram** dan **Mosaik** tidak menyembunyikan apa pun dari orang yang menerima berkas, karena gambar aslinya masih tersimpan di dalamnya. Untuk menghapus gambar asli, pilih **Berkas**, lalu **Info**, lalu **Periksa Publikasi**, dan klik **Hapus Asli** di sebelah **Gambar asli disimpan di bawah efek gambar**. Gambar kemudian hanya menyimpan tampilan jadinya, dan **Atur Ulang Gambar** tidak dapat lagi mengembalikan gambar asli. Daftar yang sama memiliki **Bagian gambar yang dipotong**: gambar yang dipotong masih menyimpan bagian yang Anda potong dari pandangan, dan **Hapus Bagian yang Dipotong** memangkas setiap gambar hanya sampai bagian yang tampak, sehingga halaman tetap terlihat persis seperti sebelumnya (gambar dengan efek dibuat terlebih dahulu menjadi gambar jadi, dan gambar yang digambar lebih kecil daripada ukuran penyimpanannya dibiarkan apa adanya, dan daftar akan menyatakannya). Selama efek masih dihitung, gambar **Buram** atau **Mosaik** tampil sebagai bidang warna rata dari warna rata-rata, tidak pernah sebagai gambar yang disembunyikannya, dan pemutaran slaid, pencetakan, serta penyimpanan menunggu hingga selesai.
- **Ubah Warna**: jadikan gambar Skala Abu-abu, Sepia, Pudar, Hitam dan Putih, atau rona aksen. **Atur Warna Transparan** membuat warna di sudut kiri atas gambar menjadi tembus pandang.
- **Transparansi…**: memudarkan seluruh gambar.
- **Atur Ulang Gambar**: menghapus setiap perubahan dalam daftar ini, serta bingkai, bentuk, dan efek gambar. Pemotongan juga dihapus, sehingga bingkai menampilkan seluruh gambar. Klik panah di sebelahnya untuk **Atur Ulang Gambar & Ukuran**, yang juga mengembalikan gambar ke ukuran yang dimilikinya dalam berkas.
- **Kompres Gambar…**: memperkecil berkas dengan menurunkan detail menjadi 300, 220, atau 96 ppi (piksel per inci). Secara bawaan, semua gambar diubah dan area yang dipotong dihapus.
- **Ubah ke Bentuk**: mengubah gambar SVG (gambar yang dibuat dari garis dan bentuk) menjadi bentuk yang dapat Anda sunting, dipotong di tempat gambar memotongnya. Teks dan gambar di dalamnya tidak disertakan.

## Gaya gambar, bingkai, dan efek

Gunakan grup **Gaya Gambar** pada tab **Format Gambar**:

- **Galeri** menampilkan sekitar dua puluh gaya siap pakai: bingkai, bayangan, pantulan, tepi lembut, bentuk membulat dan oval, putaran dalam ruang, cahaya, dan bevel. Bevel adalah tepi miring yang membuat gambar tampak timbul. Setiap kotak menampilkan warna Anda. Klik salah satu untuk memberikan gaya itu pada gambar. Gaya mengatur bentuk, bingkai, dan efek sekaligus, dan menggantikan yang sudah dimiliki gambar. Pemotongan, ukuran, dan warna tetap dipertahankan.
- **Bingkai Gambar** mengatur warna, **Ketebalan** (seberapa tebal garisnya), dan **Garis Putus-putus** (garis padat, titik-titik, atau putus-putus). **Tanpa Garis Tepi** menghapus bingkai.
- **Efek Gambar** membuka **Bayangan**, **Pantulan**, **Cahaya**, **Tepi Lembut**, **Bevel**, dan **Rotasi 3-D**. Masing-masing memiliki pilihan siap pakai. Pilih salah satu untuk menambahkannya. Efek lain tetap ada. Pilih entri pertama, seperti **Tanpa Bayangan**, untuk menghapus salah satu efek. **Opsi Efek Lainnya…** membuka **Format Objek**.

Setiap perubahan ini adalah satu langkah untuk diurungkan.

## Keterangan, teks alternatif, dan pertukaran

- **Format Gambar > Gaya Gambar > Keterangan** menambahkan kotak teks di bawah gambar.
- Teks alternatif adalah deskripsi singkat untuk orang yang tidak dapat melihat gambar, misalnya pengguna pembaca layar. Klik kanan gambar, pilih **Format Objek…**, buka tab **Teks Alternatif**, lalu ketik di **Teks alternatif**.
- **Format Gambar > Sisipkan > Ganti Gambar** memasukkan berkas lain ke bingkai yang sama. Bingkai mempertahankan ukuran, tempat, dan tampilannya: bingkai, bentuk, efek, dan perubahan warna. Jika gambar baru memiliki bentuk yang sama dengan yang lama, pemotongan juga dipertahankan. Jika bentuknya berbeda, gambar memenuhi bingkai. Klik panah di sebelah **Ganti Gambar** lalu pilih **Dari Papan Klip** untuk menggunakan gambar yang Anda salin, bukan berkas; cara ini sama, dan tidak tersedia jika papan klip tidak berisi gambar.
- Untuk menukar dua gambar, seret satu ke atas yang lain. Saat tip menampilkan **Lepaskan untuk menukar gambar**, lepaskan tombol mouse: gambar akan bertukar bingkai, dan bingkai yang Anda seret kembali ke tempat semula. Atau tahan Shift, klik kedua gambar, lalu klik **Tukar**. Tahan Ctrl saat menyeret untuk menyalin gambar. Salinan yang Anda lepaskan di atas gambar lain tetap berada di tempat Anda meletakkannya, dan tidak ada yang bertukar.

## Menyisipkan lembar kerja

Lembar kerja adalah kisi kecil berisi sel, dengan angka, teks, dan rumus, yang berada di halaman. Untuk menambahkannya, klik **Sisipkan > Tabel > Lembar Kerja**, lalu arahkan kursor ke kisi untuk memilih jumlah kolom dan baris yang akan ditampilkan, kemudian klik. Anda juga dapat menggunakan tombol panah untuk memilih, lalu tekan **Enter**. Lembar kerja diletakkan di tengah halaman dan langsung terbuka, sehingga Anda dapat mulai mengetik. Kisi paling besar yang ditawarkan adalah 10 kolom kali 8 baris; Anda dapat mengetik melewati ukuran itu setelah lembar kerja dimasukkan.

Pilihan lain dalam menu **Lembar Kerja** adalah **Lembar Kerja Kosong**, yang membuat lembar 7 kolom kali 10 baris, dan **Dari Papan Klip**, yang memasukkan lembar kerja yang disalin dari JeffWrite, JeffDeck, atau JeffCrunch. JeffPub menyimpan lembar kerja dalam berkasnya sendiri. Berkas .pub hanya menyimpan gambarnya. Penyisipan dan pengetikan berikutnya adalah dua langkah dalam daftar urung: urungkan sekali untuk membatalkan pengetikan, dan sekali lagi untuk menghapus lembar kerja.

Untuk mempertahankan tampilan lembar kerja, salin rentang di JeffCrunch lalu gunakan **Dari Papan Klip**: font, warna, bingkai, format angka, lebar kolom, tinggi baris, dan sel gabungan ikut terbawa. Rumus ditempel sebagai nilainya. Lembar kerja menyimpan apa yang Anda ketik dan format yang Anda terapkan saat berkas disimpan. Jenis berkas yang tidak dapat menyimpan lembar kerja hanya menyimpan gambarnya, dan **Periksa Kompatibilitas** akan menyatakannya.

## Menyunting lembar kerja di halaman

Lembar kerja yang ditempel ke halaman sebagai objek (dari JeffDeck atau JeffWrite) terbuka tepat di tempatnya. Klik dua kali, atau pilih lalu tekan **Enter**, dan sel-selnya muncul di atas halaman, dengan kotak nama dan bilah rumus di atasnya. Klik sebuah sel lalu ketik. Untuk mengakhiri, tekan **Esc**, klik di luar lembar kerja, atau pilih perintah halaman (Simpan, Cetak, dan perintah berkas lainnya mengakhirinya lebih dulu): halaman menyimpan apa yang Anda lakukan, sebagai satu langkah yang dapat diurungkan. Selama lembar kerja terbuka, pita menampilkan tab **Beranda** milik lembar kerja, dengan grup **Font**, **Perataan**, **Angka**, **Sel**, dan **Pengeditan**, menggantikan tab biasa, dan tab biasa kembali seperti semula saat Anda selesai. Potong, Salin, dan Tempel jendela dinonaktifkan selama itu, karena perintah tersebut bekerja pada halaman; tekan **Esc** terlebih dahulu untuk menggunakannya di sana. Saat Anda mengetik dalam sel, **Esc** membatalkan entri tersebut dan membiarkan lembar kerja tetap terbuka, sedangkan cara lain untuk mengakhiri akan menyimpan entri. Jika perubahan tidak dapat disimpan (berkas akan terlalu besar), JeffPub memberi tahu Anda dan memungkinkan Anda terus menyunting atau selesai tanpa perubahan tersebut. Lembar kerja yang diputar, dibalik, atau dipotong, yang berada di halaman induk, dan yang berada dalam kelompok tidak dapat disunting dengan cara ini, dan JeffPub menyebutkan alasannya. JeffPub belum memiliki perintah Sisipkan Objek untuk lembar kerja, dan berkas .pub hanya menyimpan gambar lembar kerja.

## Melihat semua gambar

Klik **Tampilan > Tampilkan > Pengelola Grafis** untuk menampilkan setiap gambar dalam panel **Pengelola Grafis**. Pilih satu gambar, lalu klik **Buka** untuk langsung menuju gambar tersebut, **Simpan Sebagai…** untuk menyimpan salinan, atau **Ganti…** untuk memilih berkas lain. Untuk gambar tertaut, tersedia juga **Perbarui Tautan**, **Ubah Tautan…**, dan **Sematkan Gambar**. Lihat [Pengelola Grafis](graphics-manager).

## Terkait

- [Pengelola Grafis](graphics-manager)
- [Membuat bentuk dan garis](shapes)
- [Memindahkan, merata, mengelompokkan, dan mengatur lapisan objek](arrange)
- [Tab Format Gambar](tab-picture-format)
