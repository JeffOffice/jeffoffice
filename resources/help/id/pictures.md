# Menambahkan dan mengatur gambar
<!-- keywords: efek gambar, bayangan, pantulan, cahaya, tepi lembut, bevel, rotasi 3-D, atur ulang gambar dan ukuran, foto, citra, sisipkan gambar, potong, clip art, halaman PDF, jpg, png, svg, ubah warna, teks alternatif, keterangan, placeholder, pengelola grafis, gambar daring, tautkan ke berkas, gambar tertaut, sisipkan dan tautkan, sematkan, gambar hilang, tautkan ulang, gambar, tautan, penyisipan gambar, kompres gambar, latar belakang, penghapusan latar belakang, lembar kerja, worksheet -->

Sebuah gambar berada di dalam bingkai. Anda dapat memotong gambar, serta memindahkan atau mengubah ukuran bingkainya.

## Sisipkan gambar dari berkas

1. Klik **Sisipkan > Ilustrasi > Gambar**.
2. Pada jendela **Sisipkan Gambar**, pilih berkas. JeffPub dapat membuka berkas PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO, dan PDF.
3. Pilih **Sisipkan**, **Tautkan ke Berkas**, atau **Sisipkan dan Tautkan** pada kotak **Sisipkan sebagai**, yang berada bersama daftar berkas dan dapat dicapai dengan tombol Tab. **Sisipkan** dipilih setiap kali jendela dibuka. Lihat "Tautkan gambar ke berkasnya," di bawah.
4. Klik **Buka**.

Gambar akan muncul di tengah halaman. Anda juga dapat menyeret berkas gambar ke halaman, dan cara ini selalu menggunakan **Sisipkan**.

JeffPub dapat membaca berkas gambar hingga 256 MB. Berkas yang lebih besar ditolak, begitu juga berkas kosong atau sesuatu yang bukan berkas biasa di diska, seperti perangkat atau pipa. Pesannya menyatakan bahwa JeffPub tidak dapat membacanya sebagai gambar.

Jika Anda memilih beberapa gambar sekaligus, gambar-gambar itu akan berjajar sebagai miniatur di area coret-coret, yaitu ruang abu-abu di samping halaman. Seret gambar yang Anda inginkan ke halaman.

Jika sebuah PDF memiliki lebih dari satu halaman, jendela **Sisipkan Halaman PDF** menampilkan setiap halaman. Pilih satu dan klik **OK**.

Gambar vektor (SVG) atau halaman PDF yang membutuhkan waktu lebih dari beberapa detik untuk digambar oleh JeffPub, misalnya yang memiliki sangat banyak bayangan lembut atau lapisan transparan, tidak akan digambar. Sebuah kotak abu-abu dengan tulisan "Gambar ini terlalu rumit untuk digambar." akan tampil di tempatnya, baik saat dicetak maupun dalam berkas ekspor, dan JeffPub menyatakannya sekali di bilah status. Gambarnya sendiri tidak hilang: gambar tetap berada di publikasi, dan penyimpanan mempertahankannya persis seperti semula. Gambar yang membutuhkan waktu lama tetapi berhasil digambar akan disimpan setelah digambar, sehingga menampilkannya lagi menjadi cepat. Pemeriksa Desain mencantumkan setiap gambar tersebut ("Gambar terlalu rumit untuk digambar dan akan dicetak sebagai kotak abu-abu."), dan sebelum Anda mencetak atau mengekspor, JeffPub bertanya sekali dengan menyebutkan jumlahnya, sehingga Anda dapat membatalkan atau melanjutkan. Dalam bingkai yang terlalu kecil untuk teksnya, hanya tanda gambar yang tampil. Foto JPEG yang akan memakan waktu jauh lebih lama untuk dibuka dibandingkan foto biasa, karena disimpan dalam terlalu banyak tahap (pindaian) atau sebagian besar berupa berkas yang sangat besar, juga diperlakukan dengan cara yang sama: foto itu dibiarkan apa adanya, tampil sebagai kotak abu-abu yang sama, dan tidak dibuka. Foto biasa jauh di bawah batas ini: foto 100 megapiksel yang disimpan dalam 10 tahap dengan berkas 40 MB dapat dibuka, begitu pula foto 24 dan 50 megapiksel yang serupa (berkas paling lambat yang diloloskan terbuka dalam sekitar 3 detik). Foto di halaman PDF dihitung dengan cara yang sama: halaman yang memuat foto dengan jumlah tahap seperti itu tidak akan digambar dan tampil sebagai kotak abu-abu. Foto berwarna penuh lebih dari sekitar 100 megapiksel yang disimpan dalam beberapa tahap memerlukan lebih dari 1 GB memori untuk dibuka, sehingga juga tidak dibuka. Foto terbanyak yang kami coba menggunakan 14 tahap, dan tidak ada yang ditolak.

## Tautkan gambar ke berkasnya

**Sisipkan** menyalin gambar ke dalam publikasi. Salinan itu ikut ke mana pun publikasi pergi, tetapi publikasi dengan banyak foto besar juga akan menjadi besar. Tautan menyimpan foto di berkasnya sendiri.

- **Sisipkan** menyalin gambar ke dalam publikasi. Ini pilihan yang biasa dipakai.
- **Tautkan ke Berkas** hanya menyimpan lokasi berkas dan pratinjau kecil, berukuran paling besar 512 piksel pada sisi terpanjangnya. Gambar di halaman, serta saat dicetak, dalam PDF, atau e-book, diambil dari berkas dengan kualitas penuh. Jika berkas dipindahkan atau dihapus, halaman akan menampilkan pratinjau kecil sebagai gantinya.
- **Sisipkan dan Tautkan** melakukan keduanya. Publikasi menyimpan gambar utuh beserta tautannya. Saat Anda membuka publikasi dan berkasnya telah berubah, JeffPub membaca ulang berkas itu dan mengganti salinannya.

JeffPub mengingat lokasi lengkap berkas, dan juga lokasinya relatif terhadap publikasi, misalnya "folder Foto di sebelahnya". Jika Anda memindahkan publikasi bersama gambar-gambarnya, lokasi relatif akan dipakai sehingga gambar ditemukan kembali. Biarkan struktur folder tetap seperti semula.

JeffPub hanya membuka berkas gambar tertaut dengan sendirinya jika berkas itu berada di folder publikasi atau di folder di dalamnya. Gambar yang ditautkan ke berkas di tempat lain akan menampilkan pratinjau tersimpannya, buram, dan diberi tanda **Belum diperbarui**, sampai Anda memilihnya dan mengklik **Perbarui Tautan** di Pengelola Grafis. Ini mencegah publikasi yang dikirim orang lain mengakses komputer Anda. Agar gambar dimuat sendiri, simpan gambar di folder publikasi.

**Pengelola Grafis** menunjukkan apakah setiap gambar berstatus **Tersemat**, **Tertaut**, **Hilang**, **Diubah**, atau **Belum diperbarui**, dan memiliki tombol untuk memperbarui tautan, mengarahkannya ke berkas lain, atau mengubahnya menjadi salinan. Lihat [Pengelola Grafis](graphics-manager).

Saat Anda menyimpan publikasi sebagai berkas `.pub`, membuat berkas Kemas dan Bawa, atau mengirimnya lewat email, JeffPub memasukkan setiap gambar tertaut ke dalam berkas secara utuh, sehingga tidak bergantung pada berkas yang tertinggal. Jika berkas tertaut hilang saat itu, atau gambarnya berstatus **Belum diperbarui**, pratinjau kecilnya yang dimasukkan. Berkas `.pub` yang Anda buka tidak pernah memiliki tautan: gambarnya masuk sebagai salinan.

## Tambahkan placeholder gambar

Placeholder adalah bingkai kosong yang menyediakan tempat untuk gambar. Klik **Sisipkan > Ilustrasi > Placeholder Gambar**, lalu klik dua kali bingkai dan pilih berkas. Gambar akan mengisi bingkai, dan tepi yang menonjol akan disembunyikan. Placeholder kosong tidak tercetak.

## Cari gambar gratis secara daring

Klik **Sisipkan > Ilustrasi > Gambar Daring**. Panel **Gambar Daring** mencari di dua pustaka gambar gratis yang berlisensi terbuka: Openverse, yang mencakup banyak koleksi, dan Wikimedia Commons, pustaka gambar Wikipedia.

1. Pilih pustaka, ketik yang Anda cari, misalnya "kandang merah", lalu tekan Enter.
2. Klik gambar untuk melihat pembuatnya dan lisensinya. Lisensi adalah seperangkat aturan penggunaan gambar. Kebanyakan mengharuskan Anda mencantumkan nama pembuatnya.
3. Klik **Sisipkan**. JeffPub menaruh gambar di halaman dan menggunakan judulnya sebagai teks alternatif. Dengan opsi **Tambahkan kredit di bawah gambar** dicentang, baris seperti "Kandang merah" oleh Pat Lee, CC BY 2.0 akan muncul di bawahnya.

Kata pencarian Anda dikirim ke pustaka yang Anda pilih. Pastikan lisensi setiap gambar sesuai dengan cara Anda akan menggunakannya.

Satu pencarian menampilkan hingga 24 gambar. JeffPub hanya menggunakan alamat web aman (https) dari sebuah pustaka, dan membuang gambar yang alamatnya tidak demikian. Dari Wikimedia Commons, gambar yang lebarnya lebih dari 1.920 piksel diambil sebagai salinan selebar itu, bukan berkas asli yang diunggah. Unduhan lebih dari 50 MB, atau yang berjalan terlalu lama, dihentikan, dan panel akan menyatakan bahwa gambar tidak dapat diunduh atau dimuat.

## Potong gambar

Memotong menyembunyikan tepi gambar.

1. Klik gambar, lalu klik **Format Gambar > Potong > Potong**.
2. Seret pegangan untuk menyembunyikan sebagian gambar. Seret gambar untuk menggesernya di dalam bingkai.
3. Klik **Potong** lagi, atau tekan **Esc**.

Juga dalam grup **Potong**: **Rasio Aspek** memotong bingkai menjadi bentuk seperti persegi, 4 lebar kali 3 tinggi, atau 16 kali 9, di sekitar tengahnya (gambar tetap berada di tempatnya di halaman). **Pas** menampilkan seluruh gambar di dalam bingkainya, **Isi** mengisi bingkai, **Potong ke Bentuk** memangkas gambar ke bentuk seperti lingkaran, dan **Hapus Potongan** menampilkan kembali seluruh gambar.

## Ubah tampilan gambar

Pada tab **Format Gambar**, gunakan grup **Sesuaikan**:

- **Hapus Latar Belakang**: menghapus latar belakang gambar, misalnya dinding polos di belakang seseorang atau area putih di sekitar logo. Klik gambar, lalu klik **Hapus Latar Belakang**. JeffPub mencari warna di sepanjang tepi gambar dan memberi warna merah muda pada bagian yang tampak sebagai latar belakang. Jika terlalu banyak atau terlalu sedikit yang dihapus, klik **Tandai Area untuk Dipertahankan** atau **Tandai Area untuk Dihapus** pada tab **Penghapusan Latar Belakang**, lalu seret di atas gambar; jika dua tanda bertemu, tanda yang Anda buat terakhir yang berlaku. **Simpan Perubahan** (atau Enter) mengakhiri dan menyimpan hasilnya, dan **Buang Semua Perubahan** (atau Esc) mengembalikan semuanya. Seluruh sesi ini adalah satu langkah yang dapat diurungkan. Gambar tidak pernah terpotong: klik **Hapus Latar Belakang** lagi untuk melanjutkan penandaan, atau **Atur Ulang Gambar** untuk mengembalikan seluruh gambar. Gambar yang sangat besar menampilkan kotak dengan tombol **Batal** selama JeffPub bekerja. Gambar berupa garis dan bentuk (SVG) serta gambar animasi tidak dapat dihapus latar belakangnya. Berkas .jpub menyimpan penghapusan sehingga dapat diedit lagi. **Atur Ulang Gambar** membatalkan penghapusan yang dibuat di sini; **Ganti Gambar** tidak tersedia selama penandaan. Berpindah ke halaman lain, menghapus gambar, atau menyimpan akan mengakhiri Hapus Latar Belakang dan mempertahankan apa yang sudah Anda tandai. Berkas .pub, PDF, halaman web, dan e-book hanya menyimpan gambar jadi, dan Periksa Kompatibilitas menyatakannya untuk .pub. Gambar jadi disimpan pada ukuran tampilannya, sehingga bisa terlihat kabur jika program lain memperbesarnya, dan JeffPub membangunnya kembali dari aslinya setiap kali Anda menyimpan di sini.
- **Koreksi**: pilih pasangan kecerahan dan kontras, dari minus 40 hingga plus 40 persen, atau **Pertajam** dan **Lembutkan** (masing-masing 25% dan 50% ke dua arah). **Format Objek…**, di bagian bawah menu, memiliki penggeser.
- **Ubah Warna** juga memiliki lima pilihan **Suhu**: nilai negatif lebih dingin dan lebih biru, nilai positif lebih hangat dan lebih merah.
- **Efek Artistik**: menampilkan contoh kecil gambar Anda dalam setiap efek (**Buram**, **Pensil Skala Abu-abu**, **Tepi Bersinar**, dan **Mosaik**). Pilih satu untuk menggunakannya, atau **Tanpa Efek Artistik** untuk menghapusnya. Setiap pilihan adalah satu langkah urung dan **Atur Ulang Gambar** menghapusnya. Gambar aslinya tidak pernah diubah. Dalam berkas .pub, gambar jadi yang disimpan, dan **Periksa Kompatibilitas** menyatakan bahwa efek tidak dapat diubah di sana. Efek tidak mengeluarkan gambar asli dari berkas: **Buram** dan **Mosaik** tidak menyembunyikan apa pun dari orang yang menerima berkas, karena gambar aslinya masih ada di dalamnya. Untuk mengeluarkan gambar asli, pilih **Berkas**, lalu **Info**, lalu **Periksa Publikasi**, dan klik **Hapus Asli** di sebelah **Gambar asli disimpan di bawah efek gambar**. Gambar kemudian hanya menyimpan tampilan jadinya, dan **Atur Ulang Gambar** tidak lagi dapat mengembalikan gambar asli. Daftar yang sama memiliki **Bagian gambar yang dipotong**: gambar yang sudah dipotong masih menyimpan bagian yang Anda potong dari pandangan, dan **Hapus Bagian yang Dipotong** memangkas setiap gambar hanya sampai bagian yang terlihat, sehingga halaman tampak persis seperti sebelumnya (gambar dengan efek dibuat dulu menjadi gambar jadi, dan gambar yang ditampilkan lebih kecil dari ukuran penyimpanannya dibiarkan apa adanya, dan daftar akan menyatakannya). Selama efek masih dihitung, gambar **Buram** atau **Mosaik** tampil sebagai bidang warna rata dari rata-rata warnanya, tidak pernah sebagai gambar yang disembunyikannya, dan presentasi slaid, pencetakan, serta penyimpanan menunggu hingga selesai.
- **Ubah Warna**: jadikan gambar Skala Abu-abu, Sepia, Pudar, Hitam dan Putih, atau rona aksen. **Atur Warna Transparan** membuat warna di sudut kiri atas gambar menjadi tembus pandang.
- **Transparansi…**: memudarkan seluruh gambar.
- **Atur Ulang Gambar**: menghapus semua perubahan pada daftar ini, serta garis tepi, bentuk, dan efek gambar. Pemotongan juga ikut hilang, sehingga bingkai menampilkan seluruh gambar. Klik panah di sebelahnya untuk **Atur Ulang Gambar dan Ukuran**, yang juga mengembalikan gambar ke ukuran yang dimilikinya di berkasnya.
- **Kompres Gambar…**: memperkecil berkas dengan menurunkan detail menjadi 300, 220, atau 96 ppi (piksel per inci). Secara default, semua gambar diubah dan area yang dipotong dihapus.
- **Ubah ke Bentuk**: mengubah gambar SVG (gambar yang terdiri dari garis dan bentuk) menjadi bentuk yang dapat Anda sunting, dan dipotong sesuai tempat gambar aslinya terpotong. Teks dan gambar di dalamnya tidak disertakan.

## Gaya, garis tepi, dan efek gambar

Gunakan grup **Gaya Gambar** pada tab **Format Gambar**:

- **Galeri** menampilkan sekitar dua puluh lebih tampilan siap pakai: bingkai, bayangan, pantulan, tepi lembut, bentuk membulat dan oval, putaran dalam ruang, cahaya, dan bevel. Bevel adalah tepi miring yang membuat gambar tampak timbul. Setiap kotak menampilkan warna Anda. Klik salah satu untuk memberi gambar tampilan itu. Gaya mengatur bentuk, garis tepi, dan efek sekaligus, dan menggantikan yang sudah dimiliki gambar. Pemotongan, ukuran, dan warna tetap.
- **Bingkai Gambar** mengatur warna, **Ketebalan** (seberapa tebal garisnya), dan **Garis Putus-putus** (garis padat, titik-titik, atau putus-putus). **Tanpa Garis Tepi** menghapus bingkai.
- **Efek Gambar** membuka **Bayangan**, **Pantulan**, **Cahaya**, **Tepi Lembut**, **Bevel**, dan **Rotasi 3-D**. Masing-masing memiliki pilihan siap pakai. Pilih satu untuk menambahkannya. Efek lain tetap ada. Pilih entri pertama, seperti **Tanpa Bayangan**, untuk menghapus salah satu efek. **Opsi Efek Lainnya…** membuka **Format Objek**.

Setiap langkah dapat diurungkan dengan satu kali urung.

## Keterangan, teks alternatif, dan penukaran

- **Format Gambar > Gaya Gambar > Keterangan** menambahkan kotak teks di bawah gambar.
- Teks alternatif adalah deskripsi singkat untuk orang yang tidak dapat melihat gambar, misalnya pengguna pembaca layar. Klik kanan gambar, pilih **Format Objek…**, buka tab **Teks Alternatif**, lalu ketik di **Teks alternatif**.
- **Format Gambar > Sisipkan > Ganti Gambar** memasukkan berkas lain ke bingkai yang sama. Bingkai mempertahankan ukuran, tempat, dan tampilannya: garis tepi, bentuk, efek, dan perubahan warna. Jika gambar baru memiliki bentuk yang sama dengan yang lama, pemotongan juga tetap. Jika bentuknya berbeda, gambar baru akan mengisi bingkai.
- Untuk menukar dua gambar, seret salah satunya ke gambar lainnya. Saat tip menampilkan **Lepaskan untuk menukar gambar**, lepaskan tombol mouse: gambar akan bertukar bingkai, dan bingkai yang Anda seret kembali ke tempat semula. Atau tahan Shift, klik kedua gambar, lalu klik **Tukar**. Tahan Ctrl saat menyeret untuk menyalin gambar. Salinan yang Anda lepaskan di atas gambar lain tetap berada di tempat Anda meletakkannya, dan tidak ada yang bertukar.

## Sisipkan lembar kerja

Lembar kerja adalah kisi kecil berisi sel, dengan angka, teks, dan rumus, yang terletak di halaman. Untuk menambahkannya, klik **Sisipkan > Tabel > Lembar Kerja**, lalu arahkan kursor ke kisi untuk memilih berapa kolom dan baris yang ditampilkan, dan klik. Anda juga dapat menggunakan tombol panah untuk memilih, lalu tekan **Enter**. Lembar kerja diletakkan di tengah halaman dan langsung terbuka, sehingga Anda dapat mulai mengetik. Kisi paling besar yang ditawarkan adalah 10 kolom kali 8 baris; Anda dapat mengetik melebihi itu setelah lembar kerja dimasukkan.

Pilihan lain pada menu **Lembar Kerja** adalah **Lembar Kerja Kosong**, yang membuat lembar 7 kolom kali 10 baris, dan **Dari Papan Klip**, yang menempelkan lembar kerja yang disalin dari JeffWrite, JeffDeck, atau JeffCrunch. JeffPub menyimpan lembar kerja dalam berkasnya sendiri. Berkas .pub hanya menyimpan gambarnya. Penyisipan dan pengetikan setelahnya adalah dua langkah dalam daftar urung: urungkan sekali untuk membatalkan pengetikan, dan sekali lagi untuk mengeluarkan lembar kerja.

Untuk mempertahankan tampilan lembar kerja, salin rentang di JeffCrunch lalu gunakan **Dari Papan Klip**: font, warna, bingkai, format angka, lebar kolom, tinggi baris, dan sel gabungan ikut terbawa. Rumus ditempel sebagai nilainya. Lembar kerja menyimpan apa yang Anda ketik dan format yang Anda terapkan saat berkas disimpan. Jenis berkas yang tidak dapat menyimpan lembar kerja hanya menyimpan gambarnya, dan **Periksa Kompatibilitas** menyatakan hal itu.

## Sunting lembar kerja di halaman

Lembar kerja yang ditempel ke halaman sebagai objek (dari JeffDeck atau JeffWrite) terbuka tepat di tempatnya. Klik dua kali, atau pilih lalu tekan **Enter**, dan sel-selnya muncul di atas halaman, dengan kotak nama dan bilah rumus di atasnya. Klik sel dan ketik. Untuk menyelesaikan, tekan **Esc**, klik di luar lembar kerja, atau pilih perintah halaman (Simpan, Cetak, dan perintah berkas lainnya mengakhirinya lebih dulu): halaman mempertahankan apa yang Anda lakukan, sebagai satu langkah yang dapat diurungkan. Selama lembar kerja terbuka, pita menampilkan tab **Beranda** milik lembar kerja, dengan grup **Font**, **Perataan**, **Angka**, **Sel**, dan **Pengeditan**, menggantikan tab biasa; tab biasa kembali seperti semula saat Anda selesai. Potong, Salin, dan Tempel jendela dinonaktifkan selama itu, karena perintah tersebut bekerja pada halaman; tekan **Esc** lebih dulu untuk menggunakannya di sana. Saat Anda mengetik di dalam sel, **Esc** membatalkan entri itu dan membiarkan lembar kerja tetap terbuka; cara lain untuk menyelesaikan akan menyimpan entri. Jika perubahan tidak dapat disimpan (berkas akan menjadi terlalu besar), JeffPub memberi tahu dan memberi pilihan untuk tetap menyunting atau selesai tanpa perubahan itu. Lembar kerja yang diputar, dibalik, atau dipotong, yang berada di halaman induk, dan yang berada dalam kelompok tidak dapat disunting dengan cara ini, dan JeffPub menyebutkan yang mana. JeffPub belum memiliki perintah Sisipkan Objek untuk lembar kerja, dan berkas .pub hanya menyimpan gambar lembar kerja.

## Lihat semua gambar

Klik **Tampilan > Tampilkan > Pengelola Grafis** untuk mendaftar setiap gambar di panel **Pengelola Grafis**. Pilih satu gambar, lalu klik **Buka** untuk langsung menuju gambar itu, **Simpan Sebagai…** untuk menyimpan salinan, atau **Ganti…** untuk memilih berkas lain. Untuk gambar tertaut, tersedia juga **Perbarui Tautan**, **Ubah Tautan…**, dan **Sematkan Gambar**. Lihat [Pengelola Grafis](graphics-manager).

## Terkait

- [Pengelola Grafis](graphics-manager)
- [Menggambar bentuk dan garis](shapes)
- [Memindahkan, merapikan, mengelompokkan, dan mengatur lapisan objek](arrange)
- [Tab Format Gambar](tab-picture-format)
