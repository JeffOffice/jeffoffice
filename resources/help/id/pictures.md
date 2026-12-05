# Menambahkan dan menyesuaikan gambar
<!-- keywords: efek gambar, bayangan, pantulan, cahaya, tepi lembut, bevel, rotasi 3-D, atur ulang gambar dan ukuran, foto, citra, sisipkan gambar, potong, clip art, halaman PDF, jpg, png, svg, ubah warna, teks alternatif, keterangan, placeholder, pengelola grafis, gambar daring, tautkan ke berkas, gambar tertaut, sisipkan dan tautkan, tersemat, gambar hilang, tautkan ulang, gambar, tautan gambar, efek 3-D, bingkai gambar, tata letak gambar -->

Sebuah gambar berada di dalam bingkai. Anda dapat memotong gambar, serta memindahkan atau mengubah ukuran bingkainya.

## Sisipkan gambar dari berkas

1. Klik **Sisipkan > Ilustrasi > Gambar**.
2. Di jendela **Sisipkan Gambar**, pilih berkas. JeffPub membuka berkas PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO, dan PDF.
3. Pilih **Sisipkan**, **Tautkan ke Berkas**, atau **Sisipkan dan Tautkan** di kotak **Sisipkan sebagai**, yang berada di samping daftar berkas dan dapat dicapai dengan tombol Tab. **Sisipkan** dipilih setiap kali jendela dibuka. Lihat "Tautkan gambar ke berkasnya" di bawah.
4. Klik **Buka**.

Gambar akan muncul di tengah halaman. Anda juga dapat menyeret berkas gambar ke halaman, dan cara ini selalu menggunakan **Sisipkan**.

JeffPub membaca berkas gambar hingga 256 MB. Berkas yang lebih besar ditolak, begitu pula berkas kosong atau sesuatu yang bukan berkas biasa di disk, seperti perangkat atau pipa. Pesannya menyatakan bahwa JeffPub tidak dapat membacanya sebagai gambar.

Jika Anda memilih beberapa gambar sekaligus, gambar-gambar itu akan tersusun sebagai miniatur di area coret-coret, yaitu ruang abu-abu di samping halaman. Seret gambar yang Anda inginkan ke halaman.

Jika sebuah PDF memiliki lebih dari satu halaman, jendela **Sisipkan Halaman PDF** menampilkan setiap halaman. Pilih satu dan klik **OK**.

Gambar SVG atau halaman PDF yang membutuhkan waktu lebih dari beberapa detik untuk digambar oleh JeffPub, misalnya yang memiliki sangat banyak bayangan lembut atau lapisan transparan, tidak akan digambar. Di tempatnya muncul kotak abu-abu dengan tulisan "This picture is too complex to draw." (Gambar ini terlalu rumit untuk digambar), baik saat dicetak maupun di berkas hasil ekspor, dan JeffPub memberi tahu hal itu sekali di bilah status. Gambar itu sendiri tidak hilang: gambar tetap berada dalam publikasi, dan penyimpanan mempertahankannya persis seperti semula. Gambar yang membutuhkan waktu lama tetapi akhirnya digambar akan disimpan setelah digambar, sehingga menampilkannya lagi terasa cepat. Pemeriksa Desain mencantumkan setiap gambar tersebut ("A picture is too complex to draw and will print as a gray box."), dan sebelum mencetak atau mengekspor, JeffPub bertanya sekali sambil menyebutkan jumlahnya, sehingga Anda dapat membatalkan atau melanjutkan. Dalam bingkai yang terlalu kecil untuk menampung tulisan, hanya tanda gambar yang tampak. Foto JPEG yang membutuhkan waktu jauh lebih lama untuk dibuka dibandingkan foto asli, karena disimpan dalam begitu banyak lintasan (pemindaian) atau sebagian besar berupa berkas yang sangat besar, diperlakukan dengan cara yang sama: foto disimpan apa adanya, tampil sebagai kotak abu-abu yang sama, dan tidak dibuka. Foto asli jauh di bawah batas ini: foto 100 megapiksel yang disimpan dalam 10 lintasan dengan berkas 40 MB dapat dibuka, begitu pula foto 24 dan 50 megapiksel yang serupa (berkas paling lambat yang diloloskan terbuka sekitar 3 detik). Foto di halaman PDF dihitung dengan cara yang sama: halaman yang memuat foto dengan jumlah lintasan seperti itu tidak akan digambar, dan tampil sebagai kotak abu-abu. Foto berwarna penuh lebih dari sekitar 100 megapiksel yang disimpan dalam beberapa lintasan membutuhkan lebih dari 1 GB memori untuk dibuka, sehingga juga tidak dibuka. Foto terbesar yang kami uji menggunakan 14 lintasan, dan tidak ada yang ditolak.

## Tautkan gambar ke berkasnya

**Sisipkan** menaruh salinan gambar di dalam publikasi. Salinan itu ikut ke mana pun publikasi pergi, tetapi publikasi dengan banyak foto besar juga menjadi besar. Tautan membiarkan foto tetap berada di berkasnya sendiri.

- **Sisipkan** menyalin gambar ke dalam publikasi. Ini pilihan yang biasa dipakai.
- **Tautkan ke Berkas** hanya menyimpan lokasi berkas dan pratinjau kecil, dengan sisi terpanjang paling besar 512 piksel. Gambar di halaman, dan dalam cetakan, PDF, atau e-book, diambil dari berkas dengan kualitas penuh. Jika berkas dipindahkan atau dihapus, halaman menampilkan pratinjau kecil sebagai gantinya.
- **Sisipkan dan Tautkan** melakukan keduanya. Publikasi menyimpan seluruh gambar beserta tautannya. Saat Anda membuka publikasi dan berkas telah berubah, JeffPub membaca ulang berkas dan mengganti salinannya.

JeffPub mengingat lokasi lengkap berkas, dan juga letaknya relatif terhadap publikasi, seperti "folder Foto di sebelahnya". Jika Anda memindahkan publikasi dan gambar-gambarnya bersama-sama, lokasi kedua yang berlaku, sehingga gambar ditemukan kembali. Biarkan folder tetap seperti semula.

JeffPub hanya membuka berkas gambar tertaut secara otomatis jika berkas itu berada di folder publikasi atau di folder di dalamnya. Gambar yang ditautkan ke berkas di tempat lain menampilkan pratinjau yang tersimpan, buram, dan ditandai **Belum diperbarui**, sampai Anda memilihnya dan klik **Perbarui Tautan** di Pengelola Grafis. Ini mencegah publikasi yang dikirim seseorang kepada Anda mengakses komputer Anda. Agar gambar dimuat sendiri, simpan gambar di folder publikasi.

**Pengelola Grafis** menunjukkan apakah setiap gambar **Tersemat**, **Tertaut**, **Hilang**, **Diubah**, atau **Belum diperbarui**, dan memiliki tombol untuk memperbarui tautan, mengarahkannya ke berkas lain, atau menjadikannya salinan. Lihat [Pengelola Grafis](graphics-manager).

Saat Anda menyimpan publikasi sebagai berkas `.pub`, membuat berkas Pack and Go, atau mengirimnya lewat email, JeffPub memasukkan setiap gambar tertaut ke dalam berkas secara utuh, sehingga tidak bergantung pada berkas yang tertinggal. Jika berkas tertaut hilang pada saat itu, atau gambarnya **Belum diperbarui**, pratinjau kecilnya yang dimasukkan sebagai gantinya. Berkas `.pub` yang Anda buka tidak pernah memiliki tautan: gambarnya masuk sebagai salinan.

## Tambahkan placeholder gambar

Placeholder adalah bingkai kosong yang menyediakan tempat untuk gambar. Klik **Sisipkan > Ilustrasi > Placeholder Gambar**, lalu klik dua kali bingkai dan pilih berkas. Gambar akan mengisi bingkai, dan bagian tepi yang menjorok disembunyikan. Placeholder kosong tidak dicetak.

## Cari gambar gratis di internet

Klik **Sisipkan > Ilustrasi > Gambar Daring**. Panel **Gambar Daring** mencari di dua pustaka gambar gratis yang berlisensi terbuka: Openverse, yang mencakup banyak koleksi, dan Wikimedia Commons, pustaka gambar Wikipedia.

1. Pilih pustaka, ketik yang Anda cari, misalnya "red barn", lalu tekan Enter.
2. Klik gambar untuk melihat siapa pembuatnya dan lisensinya. Lisensi adalah seperangkat aturan penggunaan gambar. Sebagian besar meminta Anda mencantumkan nama pembuatnya.
3. Klik **Sisipkan**. JeffPub menaruh gambar di halaman dan menggunakan judulnya sebagai teks alternatif. Dengan **Tambahkan kredit di bawah gambar** dicentang, baris seperti "Red barn" oleh Pat Lee, CC BY 2.0 ditambahkan di bawahnya.

Kata pencarian Anda dikirim ke pustaka yang Anda pilih. Pastikan lisensi setiap gambar sesuai dengan cara Anda menggunakannya.

Satu pencarian menampilkan hingga 24 gambar. JeffPub hanya menggunakan alamat web aman (https) dari sebuah pustaka, dan membuang gambar yang alamatnya tidak aman. Dari Wikimedia Commons, gambar yang lebarnya lebih dari 1.920 piksel diambil sebagai salinan selebar itu, bukan berkas asli. Unduhan lebih dari 50 MB, atau yang memakan waktu terlalu lama, dihentikan, dan panel menyatakan bahwa gambar tidak dapat diunduh atau dimuat.

## Potong gambar

Memotong berarti menyembunyikan bagian tepi gambar.

1. Klik gambar, lalu klik **Format Gambar > Potong > Potong**.
2. Seret pegangan untuk menyembunyikan sebagian gambar. Seret gambar untuk menggesernya di dalam bingkai.
3. Klik Potong lagi, atau tekan Esc.

Juga di grup **Potong**: **Rasio Aspek** memotong bingkai menjadi bentuk seperti persegi, 4 lebar kali 3 tinggi, atau 16 kali 9, di sekitar titik tengahnya (gambar tetap berada di posisinya di halaman). **Pas** menampilkan seluruh gambar di dalam bingkainya, **Isi** mengisi bingkai, **Potong ke Bentuk** memangkas gambar menjadi bentuk seperti lingkaran, dan **Hapus Potongan** menampilkan kembali seluruh gambar.

## Ubah tampilan gambar

Pada tab **Format Gambar**, gunakan grup **Sesuaikan**:

- **Hapus Latar Belakang**: menghilangkan latar belakang gambar, misalnya dinding polos di belakang orang atau bagian putih di sekitar logo. Klik gambar, lalu klik **Hapus Latar Belakang**. JeffPub mencari warna di sepanjang tepi gambar dan memberi warna merah muda pada bagian yang tampak sebagai latar belakang. Jika terlalu banyak atau terlalu sedikit yang terhapus, klik **Tandai Area untuk Dipertahankan** atau **Tandai Area untuk Dihapus** di tab **Penghapusan Latar Belakang**, lalu seret di atas gambar; jika dua tanda bertemu, tanda yang Anda buat terakhir yang berlaku. **Simpan Perubahan** (atau Enter) mengakhiri proses dan menyimpan hasilnya, dan **Buang Semua Perubahan** (atau Esc) mengembalikan semuanya. Seluruh sesi ini menjadi satu langkah yang dapat diurungkan. Gambar tidak pernah terpotong: klik **Hapus Latar Belakang** lagi untuk melanjutkan penandaan, atau **Atur Ulang Gambar** untuk mengembalikan seluruh gambar. Gambar yang sangat besar menampilkan kotak dengan **Batal** selama JeffPub bekerja. Gambar yang terdiri dari garis dan bentuk (SVG) serta gambar animasi tidak dapat dihapus latar belakangnya. Berkas .jpub menyimpan penghapusan sehingga dapat diedit lagi. **Atur Ulang Gambar** membatalkan penghapusan yang dibuat di sini; **Ganti Gambar** tidak tersedia saat Anda sedang menandai. Berpindah ke halaman lain, menghapus gambar, atau menyimpan mengakhiri Hapus Latar Belakang dan mempertahankan tanda yang sudah Anda buat. Berkas .pub, PDF, halaman web, dan e-book hanya menyimpan gambar jadi, dan Periksa Kompatibilitas memberi tahu hal itu untuk .pub. Gambar jadi disimpan dalam ukuran tampilannya, sehingga dapat terlihat kurang tajam jika program lain memperbesarnya, dan JeffPub membangunnya kembali dari gambar asli setiap kali Anda menyimpan di sini.
- **Koreksi**: pilih pasangan kecerahan dan kontras, dari minus 40 hingga plus 40 persen, atau **Pertajam** atau **Lembutkan** (masing-masing 25% dan 50%). **Format Objek…**, di bagian bawah menu, memiliki penggeser.
- **Ubah Warna** juga memiliki lima pilihan **Suhu**: nilai negatif lebih dingin dan lebih biru, nilai positif lebih hangat dan lebih merah.
- **Efek Artistik**: menampilkan contoh kecil gambar Anda dalam setiap efek (**Kabur**, **Pensil Skala Abu-abu**, **Cahaya Tepi**, dan **Mosaik**). Pilih satu untuk menggunakannya, atau **Tanpa Efek Artistik** untuk menghapusnya. Setiap pilihan adalah satu langkah untuk diurungkan, dan **Atur Ulang Gambar** menghapusnya. Gambar itu sendiri tidak pernah diubah. Dalam berkas .pub, gambar jadi yang disimpan, dan **Periksa Kompatibilitas** menyatakan efeknya tidak dapat diubah di sana. Efek tidak menghapus gambar asli dari berkas: **Kabur** dan **Mosaik** tidak menyembunyikan apa pun dari orang yang menerima berkas, karena gambar asli masih ada di dalamnya. Untuk mengeluarkan gambar asli, pilih **Berkas**, lalu **Info**, lalu **Periksa Publikasi**, dan klik **Hapus Asli** di samping **Gambar asli disimpan di bawah efek gambar**. Gambar hanya menyimpan tampilan jadinya, dan **Atur Ulang Gambar** tidak lagi dapat mengembalikan gambar asli. Daftar yang sama memiliki **Bagian gambar yang dipotong**: gambar yang dipotong masih menyimpan bagian yang Anda potong dari pandangan, dan **Hapus Bagian yang Dipotong** memangkas setiap gambar hanya sampai bagian yang tampak, sehingga halaman terlihat persis seperti sebelumnya (gambar dengan efek lebih dulu dijadikan gambar jadi, dan gambar yang digambar lebih kecil daripada ukuran penyimpanannya dibiarkan apa adanya, dan daftar akan memberi tahu hal itu). Selama efek masih dihitung, gambar **Kabur** atau **Mosaik** tampil sebagai bidang warna rata dari rata-rata warnanya, tidak pernah sebagai gambar yang disembunyikannya, dan presentasi slaid, pencetakan, serta penyimpanan menunggu hingga proses itu selesai.
- **Ubah Warna**: jadikan gambar Skala Abu-abu, Sepia, Pudar, Hitam dan Putih, atau rona aksen. **Atur Warna Transparan** membuat warna di sudut kiri atas gambar menjadi tembus pandang.
- **Transparansi…**: membuat seluruh gambar memudar.
- **Atur Ulang Gambar**: menghapus semua perubahan dalam daftar ini, serta bingkai, bentuk, dan efek gambar. Pemotongan juga dihapus, sehingga bingkai menampilkan seluruh gambar. Klik panah di sebelahnya untuk **Atur Ulang Gambar & Ukuran**, yang juga mengembalikan gambar ke ukuran yang dimilikinya di berkasnya.
- **Kompres Gambar…**: memperkecil berkas dengan menurunkan detail menjadi 300, 220, atau 96 ppi (piksel per inci). Secara bawaan, semua gambar diubah dan area yang dipotong dihapus.
- **Konversi ke Bentuk**: mengubah gambar SVG (gambar yang terdiri dari garis dan bentuk) menjadi bentuk yang dapat Anda edit, dipotong di tempat gambar asli memotongnya. Teks dan gambar di dalamnya tidak disertakan.

## Gaya, bingkai, dan efek gambar

Gunakan grup **Gaya Gambar** pada tab **Format Gambar**:

- **Galeri** menampilkan sekitar dua puluh tampilan siap pakai: bingkai, bayangan, pantulan, tepi lembut, bentuk membulat dan oval, putaran dalam ruang, cahaya, dan bevel. Bevel adalah tepi miring yang membuat gambar tampak timbul. Setiap kotak menampilkan warna Anda. Klik salah satu untuk memberi gambar tampilan itu. Gaya mengatur bentuk, bingkai, dan efek sekaligus, dan menggantikan yang sudah dimiliki gambar. Pemotongan, ukuran, dan warna tetap.
- **Bingkai Gambar** mengatur warna, **Bobot** (seberapa tebal garisnya), dan **Garis Putus-putus** (garis padat, titik-titik, atau putus-putus). **Tanpa Garis Tepi** menghapus bingkai.
- **Efek Gambar** membuka **Bayangan**, **Pantulan**, **Cahaya**, **Tepi Lembut**, **Bevel**, dan **Rotasi 3-D**. Masing-masing memiliki pilihan siap pakai. Pilih satu untuk menambahkannya. Efek lain tetap ada. Pilih entri pertama, seperti **Tanpa Bayangan**, untuk menghapus salah satu efek. **Opsi Efek Lainnya…** membuka **Format Objek**.

Setiap langkah dapat diurungkan dengan satu kali urung.

## Keterangan, teks alternatif, dan penukaran

- **Format Gambar > Gaya Gambar > Keterangan** menambahkan kotak teks di bawah gambar.
- Teks alternatif adalah deskripsi singkat untuk orang yang tidak dapat melihat gambar, misalnya pengguna pembaca layar. Klik kanan gambar, pilih **Format Objek…**, buka tab **Teks Alternatif**, lalu ketik di **Teks alternatif**.
- **Format Gambar > Sisipkan > Ganti Gambar** memasukkan berkas lain ke bingkai yang sama. Bingkai tetap mempertahankan ukuran, tempat, dan tampilannya: bingkai, bentuk, efek, dan perubahan warna. Jika gambar baru memiliki bentuk yang sama dengan yang lama, pemotongan juga tetap. Jika bentuknya berbeda, gambar mengisi bingkai.
- Untuk menukar dua gambar, seret salah satunya ke gambar yang lain. Saat tip menampilkan **Lepaskan untuk menukar gambar**, lepaskan: gambar berpindah bingkai, dan bingkai yang Anda seret kembali ke tempat semula. Atau tahan Shift, klik kedua gambar, lalu klik **Tukar**. Tahan Ctrl saat menyeret untuk menyalin gambar. Salinan yang Anda lepas di atas gambar lain tetap berada di tempat Anda meletakkannya, dan tidak ada yang bertukar.

## Edit lembar kerja di halaman

Lembar kerja yang ditempel ke halaman sebagai objek (dari JeffDeck atau JeffWrite) terbuka tepat di tempatnya. Klik dua kali, atau pilih lalu tekan **Enter**, dan sel-selnya muncul di atas halaman, dengan kotak nama dan bilah rumus di atasnya. Klik sel lalu ketik. Untuk menyelesaikan, tekan **Esc**, klik di luar lembar kerja, atau pilih perintah halaman (Simpan, Cetak, dan perintah berkas lainnya akan mengakhirinya terlebih dahulu): halaman menyimpan apa yang Anda kerjakan, sebagai satu langkah yang dapat diurungkan. Selama lembar kerja terbuka, pita menampilkan tab **Beranda** milik lembar kerja, dengan grup **Font**, **Perataan**, **Angka**, **Sel**, dan **Pengeditan**, menggantikan tab biasa, dan tab biasa kembali seperti semula saat Anda selesai. Potong, Salin, dan Tempel jendela dinonaktifkan selama itu, karena perintah tersebut bekerja di halaman; tekan **Esc** terlebih dahulu untuk menggunakannya di sana. Saat Anda mengetik di dalam sel, **Esc** membatalkan entri itu dan membiarkan lembar kerja tetap terbuka, sedangkan cara lain untuk mengakhiri akan menyimpan entri tersebut. Jika perubahan tidak dapat disimpan (berkas akan terlalu besar), JeffPub memberi tahu Anda dan membiarkan Anda terus mengedit atau selesai tanpa perubahan tersebut. Lembar kerja yang diputar, dibalik, atau dipotong, yang berada di halaman induk, dan yang berada di dalam kelompok tidak dapat diedit dengan cara ini, dan JeffPub menyebutkan mana yang dimaksud. JeffPub belum memiliki perintah Sisipkan Objek untuk lembar kerja, dan berkas .pub hanya menyimpan gambar dari lembar kerja.

## Lihat setiap gambar

Klik **Tampilan > Tampilkan > Pengelola Grafis** untuk menampilkan daftar setiap gambar di panel **Pengelola Grafis**. Pilih satu, lalu klik **Buka** untuk langsung menuju ke gambar itu, **Simpan Sebagai…** untuk menyimpan salinan, atau **Ganti…** untuk memilih berkas lain. Untuk gambar tertaut, panel ini juga memiliki **Perbarui Tautan**, **Ubah Tautan…**, dan **Tersemat Gambar**. Lihat [Pengelola Grafis](graphics-manager).

## Terkait

- [Pengelola Grafis](graphics-manager)
- [Menggambar bentuk dan garis](shapes)
- [Memindahkan, meratakan, mengelompokkan, dan mengatur lapisan objek](arrange)
- [Tab Format Gambar](tab-picture-format)
