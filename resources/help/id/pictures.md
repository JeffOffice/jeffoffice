# Menambahkan dan menyesuaikan gambar
<!-- keywords: efek gambar, bayangan, pantulan, cahaya, tepi lembut, bevel, rotasi 3-D, atur ulang gambar dan ukuran, foto, citra, sisipkan gambar, potong, clip art, halaman PDF, jpg, png, svg, ubah warna, teks alternatif, keterangan, placeholder, pengelola grafis, gambar daring, tautkan ke berkas, gambar tertaut, sisipkan dan tautkan, sematkan, gambar hilang, tautkan ulang, gambar, foto, tautan, ilustrasi -->

Gambar berada di dalam sebuah bingkai. Anda dapat memotong gambar, serta memindahkan atau mengubah ukuran bingkainya.

## Menyisipkan gambar dari berkas

1. Klik **Sisipkan > Ilustrasi > Gambar**.
2. Di jendela **Sisipkan Gambar**, pilih berkas. JeffPub dapat membuka berkas PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO, dan PDF.
3. Pilih **Sisipkan**, **Tautkan ke Berkas**, atau **Sisipkan dan Tautkan** di kotak **Sisipkan sebagai**, yang berada bersama daftar berkas dan dapat dijangkau dengan tombol Tab. **Sisipkan** dipilih setiap kali jendela dibuka. Lihat "Menautkan gambar ke berkasnya" di bawah.
4. Klik **Buka**.

Gambar akan muncul di tengah halaman. Anda juga dapat menyeret berkas gambar ke halaman, yang selalu menggunakan **Sisipkan**.

JeffPub membaca berkas gambar hingga 256 MB. Berkas yang lebih besar akan ditolak, begitu pula berkas kosong atau apa pun yang bukan berkas biasa di disk, seperti perangkat atau pipa. Pesannya menyatakan bahwa JeffPub tidak dapat membacanya sebagai gambar.

Jika Anda memilih beberapa gambar sekaligus, gambar-gambar itu akan tersusun sebagai miniatur di area coret-coret, yaitu ruang abu-abu di samping halaman. Seret gambar yang Anda inginkan ke halaman.

Jika sebuah PDF memiliki lebih dari satu halaman, jendela **Sisipkan Halaman PDF** menampilkan setiap halaman. Pilih satu dan klik **OK**.

Gambar SVG atau halaman PDF yang membutuhkan waktu lebih dari beberapa detik untuk digambar oleh JeffPub, misalnya yang memiliki sangat banyak bayangan lembut atau lapisan tembus pandang, tidak akan digambar. Sebuah kotak abu-abu dengan tulisan "Gambar ini terlalu rumit untuk digambar." akan tampil di tempatnya, baik saat dicetak maupun di berkas yang diekspor, dan JeffPub memberi tahu hal ini sekali di bilah status. Gambarnya sendiri tidak hilang: gambar tetap berada di publikasi, dan saat disimpan, gambar dipertahankan persis seperti semula. Gambar yang membutuhkan waktu lama tetapi berhasil digambar akan disimpan setelah digambar, sehingga menampilkannya lagi menjadi cepat. Pemeriksa Desain mencantumkan setiap gambar tersebut ("Sebuah gambar terlalu rumit untuk digambar dan akan dicetak sebagai kotak abu-abu."). Sebelum mencetak atau mengekspor, JeffPub meminta konfirmasi sekali, dengan menyebutkan jumlahnya, sehingga Anda dapat membatalkan atau melanjutkan. Pada bingkai yang terlalu kecil untuk menampung tulisan, hanya tanda gambar yang tampak. Foto JPEG yang akan membutuhkan waktu jauh lebih lama untuk dibuka dibandingkan foto asli, karena disimpan dalam terlalu banyak tahap (pemindaian) atau sebagian besar berupa berkas yang sangat besar, diperlakukan dengan cara yang sama: disimpan apa adanya, tampil sebagai kotak abu-abu yang sama, dan tidak dibuka. Foto asli jauh di bawah batas ini: foto 100 megapiksel yang disimpan dalam 10 tahap dengan berkas 40 MB dapat dibuka, begitu pula foto 24 megapiksel dan 50 megapiksel yang serupa (berkas paling lambat yang diloloskan terbuka dalam sekitar 3 detik). Foto dalam halaman PDF dihitung dengan cara yang sama: halaman yang memuat foto dengan jumlah tahap tersebut tidak digambar dan tampil sebagai kotak abu-abu. Foto berwarna penuh lebih dari sekitar 100 megapiksel yang disimpan dalam beberapa tahap memerlukan lebih dari 1 GB memori untuk dibuka, sehingga foto tersebut juga tidak dibuka. Foto terbesar dari yang kami uji menggunakan 14 tahap, dan tidak ada yang ditolak.

## Menautkan gambar ke berkasnya

**Sisipkan** menaruh salinan gambar di dalam publikasi. Salinan itu ikut ke mana pun publikasi dibawa, tetapi publikasi dengan banyak foto besar juga ikut membesar. Tautan membiarkan foto tetap berada di berkasnya sendiri.

- **Sisipkan** menyalin gambar ke dalam publikasi. Ini pilihan yang paling umum.
- **Tautkan ke Berkas** hanya menyimpan lokasi berkas dan pratinjau kecil, dengan sisi terpanjang paling besar 512 piksel. Gambar di halaman, dan dalam cetakan, PDF, atau e-book, diambil dari berkas dengan kualitas penuh. Jika berkas dipindahkan atau dihapus, halaman akan menampilkan pratinjau kecil sebagai gantinya.
- **Sisipkan dan Tautkan** melakukan keduanya. Publikasi menyimpan gambar utuh beserta tautannya. Saat Anda membuka publikasi dan berkasnya telah berubah, JeffPub membaca ulang berkas itu dan mengganti salinannya.

JeffPub mengingat lokasi lengkap berkas, dan juga lokasinya relatif terhadap publikasi, misalnya "folder Foto di sebelahnya". Jika Anda memindahkan publikasi dan gambarnya bersama-sama, lokasi relatif itulah yang dipakai sehingga gambar kembali ditemukan. Biarkan folder tetap seperti semula.

JeffPub membuka berkas gambar yang ditautkan dengan sendirinya hanya jika berkas itu berada di folder publikasi atau di folder di dalamnya. Gambar yang ditautkan ke berkas di tempat lain menampilkan pratinjau tersimpannya, buram, dan diberi tanda **Belum diperbarui**, sampai Anda memilihnya dan mengklik **Perbarui Tautan** di Pengelola Grafis. Ini mencegah publikasi yang dikirim seseorang kepada Anda mengakses komputer Anda. Agar gambar dimuat dengan sendirinya, simpan gambar di folder publikasi.

**Pengelola Grafis** menunjukkan apakah setiap gambar berstatus **Tersemat**, **Tertaut**, **Hilang**, **Diubah**, atau **Belum diperbarui**, dan memiliki tombol untuk memperbarui tautan, mengarahkannya ke berkas lain, atau mengubahnya menjadi salinan. Lihat [Pengelola Grafis](graphics-manager).

Saat Anda menyimpan publikasi sebagai berkas `.pub`, membuat berkas Pack and Go, atau mengirimkannya melalui e-mail, JeffPub memasukkan setiap gambar tertaut ke dalam berkas secara utuh, sehingga tidak bergantung pada berkas yang tertinggal. Jika berkas tertaut hilang pada saat itu, atau gambarnya berstatus **Belum diperbarui**, pratinjau kecilnya yang dimasukkan sebagai gantinya. Berkas `.pub` yang Anda buka tidak pernah memiliki tautan: gambarnya dimuat sebagai salinan.

## Menambahkan placeholder gambar

Placeholder adalah bingkai kosong yang menyediakan tempat untuk gambar. Klik **Sisipkan > Ilustrasi > Placeholder Gambar**, lalu klik dua kali bingkai dan pilih berkas. Gambar akan mengisi bingkai, dan bagian tepinya yang menjorok keluar akan disembunyikan. Placeholder kosong tidak dicetak.

## Mencari gambar gratis secara daring

Klik **Sisipkan > Ilustrasi > Gambar Daring**. Panel **Gambar Daring** mencari dua pustaka gambar gratis dengan lisensi terbuka: Openverse, yang mencakup banyak koleksi, dan Wikimedia Commons, pustaka gambar Wikipedia.

1. Pilih pustaka, ketik yang Anda cari, misalnya "lumbung merah", lalu tekan Enter.
2. Klik sebuah gambar untuk melihat siapa pembuatnya dan lisensinya. Lisensi adalah seperangkat aturan untuk menggunakan gambar. Sebagian besar mengharuskan Anda mencantumkan nama pembuatnya.
3. Klik **Sisipkan**. JeffPub menaruh gambar di halaman dan menggunakan judulnya sebagai teks alternatif. Dengan **Tambahkan kredit di bawah gambar** dicentang, sebuah baris seperti "Lumbung merah" oleh Pat Lee, CC BY 2.0 akan muncul di bawahnya.

Kata pencarian Anda dikirim ke pustaka yang Anda pilih. Periksa bahwa lisensi setiap gambar sesuai dengan cara Anda akan menggunakannya.

Satu pencarian menampilkan hingga 24 gambar. JeffPub hanya menggunakan alamat web aman (https) dari sebuah pustaka, dan membuang gambar yang alamatnya bukan https. Dari Wikimedia Commons, gambar yang lebarnya lebih dari 1.920 piksel diambil sebagai salinan selebar itu, bukan unggahan asli. Unduhan lebih dari 50 MB, atau yang memakan waktu terlalu lama, akan dihentikan, dan panel akan menyatakan bahwa gambar tidak dapat diunduh atau dimuat.

## Memotong gambar

Memotong menyembunyikan tepi gambar.

1. Klik gambar, lalu klik **Format Gambar > Potong > Potong**.
2. Seret pegangan untuk menyembunyikan sebagian gambar. Seret gambar untuk menggesernya di dalam bingkai.
3. Klik **Potong** lagi, atau tekan **Esc**.

Juga di grup **Potong**: **Rasio Aspek** memotong bingkai menjadi bentuk seperti persegi, 4 lebar kali 3 tinggi, atau 16 kali 9, dengan berpusat di tengahnya (gambar tetap berada di tempatnya pada halaman). **Pas** menampilkan seluruh gambar di dalam bingkainya, **Isi** mengisi penuh bingkai, **Potong ke Bentuk** memangkas gambar menjadi bentuk seperti oval, dan **Hapus Potongan** menampilkan kembali seluruh gambar.

## Mengubah tampilan gambar

Pada tab **Format Gambar**, gunakan grup **Sesuaikan**:

- **Hapus Latar Belakang**: menghapus latar belakang gambar, seperti dinding polos di belakang seseorang atau area putih di sekitar logo. Klik gambar, lalu klik **Hapus Latar Belakang**. JeffPub mencari warna di sepanjang tepi gambar dan memberi warna merah muda pada bagian yang tampak seperti latar belakang. Jika hasilnya terlalu banyak atau terlalu sedikit yang terhapus, klik **Tandai Area untuk Dipertahankan** atau **Tandai Area untuk Dihapus** pada tab **Penghapusan Latar Belakang**, lalu seret di atas gambar; jika dua tanda bertemu, tanda yang Anda gambar terakhir yang berlaku. **Simpan Perubahan** (atau Enter) mengakhiri proses dan menyimpan hasilnya, sedangkan **Buang Semua Perubahan** (atau Esc) mengembalikan semuanya. Seluruh sesi ini menjadi satu langkah yang dapat diurungkan. Gambar tidak pernah terpotong: klik **Hapus Latar Belakang** lagi untuk melanjutkan penandaan, atau **Atur Ulang Gambar** untuk mengembalikan seluruh gambar. Gambar yang sangat besar menampilkan kotak dengan tombol **Batal** saat JeffPub bekerja. Gambar berupa gambar garis dan bentuk (SVG) serta gambar animasi tidak dapat dihapus latar belakangnya. Berkas .jpub menyimpan penghapusan ini sehingga dapat diedit kembali. **Atur Ulang Gambar** membatalkan penghapusan yang dibuat di sini; **Ganti Gambar** tidak tersedia saat Anda sedang menandai. Berpindah ke halaman lain, menghapus gambar, atau menyimpan akan mengakhiri Hapus Latar Belakang dan menyimpan apa yang sudah Anda tandai. Berkas .pub dan PDF, halaman web, atau e-book hanya menyimpan gambar yang sudah selesai, dan Periksa Kompatibilitas menyatakannya untuk .pub. Gambar yang sudah selesai disimpan pada ukuran tampilannya, sehingga dapat tampak lembut jika program lain memperbesarnya, dan JeffPub membangunnya kembali dari gambar asli setiap kali Anda menyimpan di sini.
- **Koreksi**: pilih pasangan kecerahan dan kontras, dari minus 40 sampai plus 40 persen, atau **Pertajam** dan **Lembutkan** (masing-masing 25% dan 50% ke kedua arah). **Format Objek…**, di bagian bawah menu, memiliki penggeser.
- **Ubah Warna** juga memiliki lima pilihan **Suhu**: negatif lebih dingin dan lebih biru, positif lebih hangat dan lebih merah.
- **Efek Artistik**: menampilkan contoh kecil gambar Anda dalam setiap efek (**Blur**, **Pensil Skala Abu-abu**, **Cahaya Tepi**, dan **Mosaik**). Pilih satu untuk menggunakannya, atau **Tanpa Efek Artistik** untuk menghapusnya. Setiap pilihan menjadi satu langkah pengurungan, dan **Atur Ulang Gambar** menghapusnya. Gambar aslinya tidak pernah diubah. Dalam berkas .pub, gambar yang sudah jadi disimpan, dan **Periksa Kompatibilitas** menyatakan bahwa efek tidak dapat diubah di sana. Efek tidak menghapus gambar asli dari berkas: **Blur** dan **Mosaik** tidak menyembunyikan apa pun dari orang yang menerima berkas, karena gambar asli masih ada di dalamnya. Untuk menghapus gambar asli, pilih **Berkas**, lalu **Info**, lalu **Periksa Publikasi**, dan klik **Hapus Asli** di samping **Gambar asli disimpan di bawah efek gambar**. Gambar kemudian hanya menyimpan tampilan akhirnya, dan **Atur Ulang Gambar** tidak dapat lagi mengembalikan gambar asli. Daftar yang sama memiliki **Bagian gambar yang dipotong**: gambar yang dipotong masih menyimpan bagian yang Anda potong di luar tampilan, dan **Hapus Bagian yang Dipotong** memangkas setiap gambar hanya ke bagian yang tampak, sehingga halaman tampak persis seperti sebelumnya (gambar dengan efek lebih dulu dijadikan gambar jadi, dan gambar yang ditampilkan lebih kecil daripada ukuran simpannya dibiarkan apa adanya, dan daftar akan menyatakannya). Selama efek masih dihitung, gambar **Blur** atau **Mosaik** tampil sebagai bidang warna rata dari rata-rata warnanya, tidak pernah sebagai gambar yang disembunyikannya, dan pemutaran slaid, pencetakan, serta penyimpanan menunggu hingga selesai.
- **Ubah Warna**: jadikan gambar Skala abu-abu, Sepia, Pudar, Hitam Putih, atau rona warna aksen. **Atur Warna Transparan** membuat warna di sudut kiri atas gambar menjadi tembus pandang.
- **Transparansi…**: memudarkan seluruh gambar.
- **Atur Ulang Gambar**: menghapus setiap perubahan dalam daftar ini, serta bingkai, bentuk, dan efek gambar. Pemotongan juga ikut dihapus, sehingga bingkai menampilkan seluruh gambar. Klik panah di sebelahnya untuk **Atur Ulang Gambar & Ukuran**, yang juga mengembalikan gambar ke ukuran yang dimilikinya di berkasnya.
- **Kompres Gambar…**: memperkecil berkas dengan menurunkan detail menjadi 300, 220, atau 96 ppi (piksel per inci). Secara default, semua gambar akan diubah dan area yang dipotong dihapus.
- **Ubah ke Bentuk**: mengubah gambar SVG (gambar yang tersusun dari garis dan bentuk) menjadi bentuk yang dapat Anda sunting, dipotong sesuai bagian yang dipangkas oleh gambar. Teks dan gambar di dalamnya tidak disertakan.

## Gaya gambar, bingkai, dan efek

Gunakan grup **Gaya Gambar** pada tab **Format Gambar**:

- **Galeri** menampilkan sekitar dua puluh lebih tampilan siap pakai: bingkai, bayangan, pantulan, tepi lembut, bentuk membulat dan oval, putaran dalam ruang, cahaya, dan bevel. Bevel adalah tepi miring yang membuat gambar tampak timbul. Setiap kotak menampilkan warna Anda. Klik salah satu untuk memberikan tampilan itu pada gambar. Sebuah gaya mengatur bentuk, bingkai, dan efek sekaligus, serta menggantikan yang sudah dimiliki gambar. Pemotongan, ukuran, dan warna tetap dipertahankan.
- **Garis Tepi Gambar** mengatur warna, **Ketebalan** (seberapa tebal garisnya), dan **Garis Putus-putus** (garis padat, titik-titik, atau putus-putus). **Tanpa Garis Tepi** menghapus bingkai.
- **Efek Gambar** membuka **Bayangan**, **Pantulan**, **Cahaya**, **Tepi Lembut**, **Bevel**, dan **Rotasi 3-D**. Masing-masing memiliki pilihan siap pakai. Pilih salah satu untuk menambahkannya. Efek lain tetap dipertahankan. Pilih entri pertama, seperti **Tanpa Bayangan**, untuk menghapus salah satu efek. **Opsi Efek Lainnya…** membuka **Format Objek**.

Setiap langkah ini dapat diurungkan dalam satu langkah.

## Keterangan, teks alternatif, dan penukaran

- **Format Gambar > Gaya Gambar > Keterangan** menambahkan kotak teks di bawah gambar.
- Teks alternatif adalah deskripsi singkat untuk orang yang tidak dapat melihat gambar, seperti pengguna pembaca layar. Klik kanan gambar, pilih **Format Objek…**, buka tab **Teks Alternatif**, lalu ketik di **Teks alternatif**.
- **Format Gambar > Sisipkan > Ganti Gambar** memasukkan berkas lain ke bingkai yang sama. Bingkai tetap mempertahankan ukuran, tempat, dan tampilannya: bingkai, bentuk, efek, dan perubahan warna. Jika gambar baru memiliki bentuk yang sama dengan yang lama, pemotongannya juga tetap dipertahankan. Jika bentuknya berbeda, gambar akan mengisi bingkai.
- Untuk menukar dua gambar, seret salah satunya ke gambar yang lain. Saat tip menampilkan **Lepaskan untuk menukar gambar**, lepaskan tombol mouse: gambar akan bertukar bingkai, dan bingkai yang Anda seret kembali ke tempat semula. Atau tahan Shift, klik kedua gambar, lalu klik **Tukar**. Tahan Ctrl saat menyeret untuk menyalin gambar. Salinan yang Anda lepas di atas gambar lain tetap berada di tempat Anda meletakkannya, dan tidak ada yang bertukar.

## Melihat semua gambar

Klik **Tampilan > Tampilkan > Pengelola Grafis** untuk mendaftar setiap gambar di panel **Pengelola Grafis**. Pilih satu, lalu klik **Buka** untuk pergi ke gambar tersebut, **Simpan Sebagai…** untuk menyimpan salinan, atau **Ganti…** untuk memilih berkas lain. Untuk gambar tertaut, tersedia juga **Perbarui Tautan**, **Ubah Tautan…**, dan **Sematkan Gambar**. Lihat [Pengelola Grafis](graphics-manager).

## Terkait

- [Pengelola Grafis](graphics-manager)
- [Menggambar bentuk dan garis](shapes)
- [Memindahkan, merapikan, mengelompokkan, dan mengatur lapisan objek](arrange)
- [Tab Format Gambar](tab-picture-format)
