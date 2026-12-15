# Membuka dan menyimpan presentasi
<!-- keywords: makro, berkas dengan makro, pptm, potm, ppsm, buka, simpan, simpan sebagai, otp, libreoffice, dikeluarkan, tutup, baru, berkas terbaru, disematkan, jenis berkas, pptx, potx, ppsx, ppt, odp, templat, tayangan, ganti nama, Ctrl+S, cadangan, format berkas, berkas lama, dokumen terbuka, dipertahankan, tidak ditampilkan, font, sematkan font, font tersemat, font hilang, simpan salinan, hanya-baca, hanya baca, buka sebagai salinan, jendela baru, salinan cadangan, templat saya, simpan sebagai templat, perbaiki, buka dan perbaiki, rusak -->

JeffDeck menyimpan pekerjaan Anda dalam berkas .pptx dan berkas .odp, serta membuka beberapa jenis berkas presentasi.

## Memulai presentasi baru

Tekan Ctrl+N. Jendela baru terbuka dengan presentasi kosong. Atau klik **Berkas > Baru**, lalu **Presentasi Kosong**. Jika jendela yang Anda gunakan berisi presentasi baru yang belum disentuh, presentasi kosong itu menggantikannya. Jika tidak, presentasi dibuka di jendela tersendiri.

## Menyimpan

Tekan Ctrl+S, atau klik **Berkas > Simpan**. Pertama kali, JeffDeck meminta nama dan lokasi. Setelah itu, Simpan menggantikan berkas dengan pekerjaan terbaru Anda. Pesan di bagian bawah akan menampilkan "Disimpan" dan nama berkasnya.

Tanda bintang (*) setelah nama di bilah judul berarti ada perubahan yang belum Anda simpan. Simpan sering-sering. Jika JeffDeck berhenti secara tiba-tiba, lihat [Pulihkan pekerjaan yang belum disimpan](recover).

Jika muncul pesan bahwa beberapa objek "belum dapat disimpan dalam jenis berkas ini", berkas tetap disimpan, tetapi JeffDeck tidak memiliki cara untuk menulis objek tersebut. Simpan juga berkas aslinya. Saat Anda menyimpan berkas .odp, pesan akan mencantumkan apa saja yang tidak dapat dimuat jenis berkas tersebut. Bagian "Menyimpan sebagai berkas .odp" di bawah menjelaskan hal-hal yang tidak dapat dimuat.

## Menyimpan dengan nama atau jenis baru

Klik **Berkas > Simpan Sebagai**, atau tekan F12. Ketik nama, pilih jenisnya, lalu klik **Simpan**. Pilihannya adalah:

- **Presentasi (*.pptx)** adalah pilihan yang biasa.
- **Templat (*.potx)** menyimpan slaid sebagai pola untuk memulai presentasi baru.
- **Tayangan (*.ppsx)** menyimpan presentasi untuk diputar.
- **Presentasi Mendukung Makro (*.pptm)**, **Templat Mendukung Makro (*.potm)**, dan **Tayangan Mendukung Makro (*.ppsm)** adalah ketiga jenis itu untuk presentasi yang memuat **makro**. Makro adalah program kecil yang menyertai sebuah berkas. JeffDeck tidak pernah menjalankan makro, dan tidak pernah membaca atau menampilkannya. Jika Anda membuka salah satu berkas ini lalu menyimpannya dengan jenis yang sama, makro dipertahankan seperti semula. Jika Anda menyimpannya sebagai .pptx, .potx, atau .ppsx, makro akan dikeluarkan dan JeffDeck akan memberi tahu Anda. Presentasi tanpa makro juga dapat disimpan dengan jenis-jenis ini, tetapi tidak ada makro yang perlu dipertahankan. Jika makro dalam sebuah berkas terlalu besar untuk dipertahankan (lebih dari 32 MB dalam satu bagian, atau 64 MB seluruhnya), JeffDeck mengeluarkannya dan memberi tahu Anda saat berkas dibuka.
- **Presentasi OpenDocument (*.odp)** menyimpan slaid dalam jenis berkas yang digunakan LibreOffice dan program gratis lainnya.
- **Templat Presentasi OpenDocument (*.otp)** adalah bentuk templat dari jenis tersebut.

Jika Anda tidak menulis akhiran, JeffDeck menambahkan akhiran yang sesuai dengan jenisnya. Setelah menyimpan, bilah judul menampilkan nama baru, dan Anda melanjutkan bekerja di berkas baru tersebut.

Presentasi yang Anda buka dari templat disimpan sebagai presentasi baru: **Simpan** meminta nama, sehingga templat tetap seperti semula. Hal yang sama berlaku untuk presentasi yang dibuka dari berkas .ppt, .pps, atau .pot lama. Presentasi yang dibuka dari berkas .odp disimpan kembali sebagai berkas .odp, menimpa berkas yang sama.

## Menyimpan salinan

Klik **Berkas > Simpan Salinan** lalu pilih nama. JeffDeck menulis presentasi ke berkas itu, dan Anda tetap bekerja di berkas semula. Nama dan perubahan yang belum disimpan pada berkas semula tetap seperti sebelumnya.

## Menyimpan salinan cadangan

Klik **Berkas > Opsi**, lalu pada tab **Umum** aktifkan **Selalu buat salinan cadangan**. Setiap kali Anda menyimpan, JeffDeck lebih dulu menyalin berkas lama ke berkas bernama "Cadangan dari" ditambah namanya, di folder yang sama. Jika salinan tidak dapat dibuat, aplikasi bertanya apakah akan menyimpan tanpa cadangan. Jawabannya adalah Tidak, kecuali Anda memilih Ya, dan berkas tetap seperti semula.

## Menyimpan sebagai templat

Templat adalah presentasi yang Anda gunakan sebagai titik awal. Klik **Berkas > Simpan sebagai Templat** lalu ketik nama. Templat (berkas **.potx**) disimpan di **Templat Saya**, dan presentasi Anda tidak berubah. Untuk memulai presentasi baru dari templat itu, klik **Berkas > Baru**, lalu klik templat di bawah **Templat Saya**. Presentasi baru belum memiliki berkas sendiri, sehingga templat tidak berubah. Untuk menghapus templat dari daftar, klik kanan templat tersebut dan pilih **Hapus dari Templat Saya**.

## Membuka

Tekan Ctrl+O untuk langsung memilih berkas. Atau klik **Berkas > Buka**, lalu klik **Telusuri**, atau klik nama di bawah **Disematkan** atau **Presentasi Terbaru**.

Berkas dibuka di jendela ini jika jendela tersebut berisi presentasi baru yang belum disentuh. Jika tidak, berkas dibuka di jendela tersendiri.

Klik kanan nama dalam daftar untuk **Sematkan ke daftar** (nama tetap di atas), **Lepas dari daftar**, atau **Hapus dari daftar**. Nama yang berwarna abu-abu berarti JeffDeck tidak dapat menemukan berkas tersebut saat ini.

## Cara lain membuka berkas

Pada halaman **Buka**, klik **Cara Lain untuk Membuka**. Anda juga dapat mengklik kanan nama dalam daftar Terbaru.

- **Buka Hanya-Baca** membuka presentasi hanya untuk dibaca. Anda dapat melihat, berpindah antarslaid, dan menyalin, tetapi tidak dapat mengubah apa pun. Bilah judul menampilkan "Hanya Baca". Jika Anda menekan **Simpan**, JeffDeck meminta nama baru, sehingga berkas yang Anda buka tidak berubah.
- **Bilah di bagian atas berkas yang dibuka hanya untuk dibaca** menjelaskan alasannya dalam satu kalimat dan langkah berikutnya. Bilah ini dimulai dengan **Hanya Baca** dan memiliki tombol **Simpan Salinan**. Kalimatnya adalah salah satu dari berikut:
  - "Anda membuka berkas ini dengan Buka Hanya-Baca. Untuk membuat perubahan, gunakan Simpan Salinan."
  - "Berkas ini berasal dari internet atau komputer lain. Jika Anda memercayainya, pilih Aktifkan Pengeditan." Bilah ini juga memiliki tombol **Aktifkan Pengeditan**.
  - "Penulis menandai berkas ini sebagai final. Untuk membuat perubahan, buka Berkas, Info, lalu pilih Ditandai sebagai Final."
  - "Berkas ini diatur untuk selalu dibuka dalam mode baca-saja. Untuk membuat perubahan, buka Berkas, Info, lalu pilih Selalu Dibuka sebagai Baca-Saja."
  - "Berkas ini tidak dapat diubah di sini. Untuk membuat perubahan, gunakan Simpan Salinan."
- **Buka sebagai Salinan** membuka slaid sebagai presentasi baru tanpa berkas sendiri. **Simpan** meminta lokasi penyimpanannya.
- **Buka di Jendela Baru** membuka berkas di jendela tersendiri, meskipun jendela yang Anda gunakan kosong.
- **Buka dan Perbaiki** dipakai untuk berkas .pptx atau .ppt yang rusak, misalnya berkas yang terpotong saat disalin. JeffDeck memulihkan sebanyak mungkin: ia membaca setiap bagian yang dapat dibaca, mempertahankan bagian yang terhenti di tengah sampai titik terhentinya, dan mengeluarkan bagian yang tidak dapat dibaca. Untuk berkas .ppt lama, JeffDeck menemukan slaid berdasarkan isinya ketika daftar yang menunjukkan letak slaid rusak atau hilang. Jika daftar yang menjelaskan cara potongan-potongan berkas saling terhubung rusak, program mengambil setiap potongan untuk mengikuti potongan sebelumnya, lalu menampilkan apa yang ditemukannya di sana. Bagian itu mungkin berasal dari salinan presentasi yang lebih lama atau dari bagian lain berkas, sehingga pesan menyebutkan slaid tempat bagian itu dimulai dan meminta Anda membandingkannya dengan cadangan jika Anda memilikinya. Jika tebakan itu berada sebelum slaid pertama, pesan akan menyatakan bahwa seluruh presentasi disusun ulang. Jika gambar tidak dapat dipulihkan sepenuhnya, pesan akan menyatakannya. Jika daftar yang memberi urutan slaid hilang, slaid masuk sesuai urutan penyimpanannya, yang mungkin tidak sama dengan urutan semula. Berkas yang memiliki kata sandi tidak dapat diperbaiki. Slaid yang berhasil diperbaiki dibuka sebagai salinan bernama "Diperbaiki" ditambah nama berkas, dan sebuah pesan memberi tahu apa yang telah dilakukan. Berkas yang rusak tidak diubah.

## Berkas dengan kata sandi

Berkas **.pptx** atau **.odp** yang meminta kata sandi dibuka seperti biasa: JeffDeck meminta kata sandinya, dan Anda dapat mencoba lagi jika salah, atau klik **Batal**. Berkas tetap terlindungi saat Anda menyimpannya. Untuk mengubah atau menghapus kata sandi, gunakan **Berkas > Info > Enkripsi dengan Kata Sandi** (lihat Layar Berkas). Salinan yang disimpan sebagai berkas .odp juga mempertahankan kata sandinya.

## Font dalam berkas

Font adalah bentuk huruf. Tidak semua komputer memiliki setiap font. Jika komputer tidak memiliki font yang digunakan slaid Anda, komputer itu menggambar huruf dengan font lain. Akibatnya, slaid bisa tampak berbeda.

JeffDeck dapat memasukkan font yang digunakan slaid Anda ke dalam berkas. Dengan begitu, slaid tampak sama di komputer mana pun. Ini disebut penyematan. JeffDeck melakukannya setiap kali Anda menyimpan. Untuk mematikannya, klik **Berkas > Opsi**, buka tab **Simpan**, lalu hapus centang **Sematkan font dalam berkas**.

- JeffDeck hanya memasukkan font yang disertakan bersamanya, seperti Fraunces, Lato, dan Open Sans. Komputer lain tidak memiliki font tersebut. JeffDeck tidak pernah memasukkan font yang sudah dimiliki setiap komputer, seperti Calibri atau Arial. Font yang lisensinya melarang penyalinan ke dalam berkas akan dikeluarkan.
- JeffDeck memasukkan setiap gaya yang digunakan slaid: reguler, tebal, miring, dan tebal miring. Jika slaid hanya menggunakan gaya reguler, hanya gaya itu yang dimasukkan.
- JeffDeck memasukkan setiap huruf dari setiap font, tidak hanya yang Anda gunakan. Dengan begitu, orang yang membuka berkas tetap dapat mengubah kata-katanya.
- Berkas menjadi lebih besar. Setiap gaya font menambah sekitar 40 sampai 700 KB (satu KB adalah seribu byte). Berkas dipadatkan saat disimpan, sehingga pertambahannya sekitar setengah dari angka itu.

Saat Anda membuka berkas yang memuat font, JeffDeck menggunakannya selama presentasi terbuka. Slaid tampak seperti saat dibuat. JeffDeck tidak memasang font di komputer Anda dan tidak menyalinnya ke mana pun. Font itu hanya milik presentasi tersebut: tidak muncul di daftar font Anda, dan tidak digunakan presentasi lain. Font itu hilang saat presentasi ditutup. Jika komputer Anda sudah memiliki font tersebut, JeffDeck menggunakan salinan Anda sendiri.

JeffDeck membaca font dari berkas .pptx yang dibuat program presentasi lain, meskipun program itu memadatkannya. JeffDeck juga membaca font dari berkas .odp.

Sebuah berkas dapat memuat font yang tidak dimiliki JeffDeck. Saat menyimpan, JeffDeck memasukkan kembali font tersebut ke dalam berkas selama slaid masih menggunakannya. Ini berlaku baik opsi **Sematkan font dalam berkas** aktif maupun tidak. Jika sebuah font dalam berkas rusak atau tidak dapat dibaca, pesan yang muncul saat Anda membuka berkas akan menyatakannya.

## Jenis berkas yang dibaca JeffDeck

- **.pptx, .potx, dan .ppsx** adalah satu format dalam tiga bentuk: presentasi, templat, dan tayangan. JeffDeck membaca dan menulis ketiganya.
- **.ppt, .pps, dan .pot** adalah jenis lama. JeffDeck dapat membacanya tetapi tidak dapat menulisnya, sehingga **Simpan** meminta nama baru dan menyimpan berkas .pptx (.ppsx untuk .pps). Berkas asli tidak pernah ditimpa. Berkas lama dapat memuat animasi, suara, film, bagan, dan objek tersemat lainnya yang belum dapat dibaca JeffDeck. Saat Anda membuka berkas yang memuatnya, JeffDeck menyebutkan jenis-jenis yang ditemukan, sehingga Anda tahu apa yang tidak akan ditampilkan slaid.
- **.odp dan .otp** adalah presentasi dan templat OpenDocument. JeffDeck membaca dan menulis keduanya. Berkas .odp yang dibuka di sini disimpan sebagai .odp. Berkas .otp adalah templat, sehingga **Simpan** meminta nama baru dan menyarankan .odp.

Jika sebagian berkas tidak dapat dibaca, JeffDeck tetap membuka bagian lainnya dan menampilkan daftar bagian yang dikeluarkan. Jika seluruh berkas tidak dapat dibaca, JeffDeck memberi tahu alasannya.

## Menyimpan sebagai berkas .odp

Berkas .odp dibuka di LibreOffice Impress dengan slaid, master, gambar, catatan, dan komentar Anda, serta tampilan yang ditunjukkan JeffDeck. Berkas ini juga memuat animasi, transisi slaid, presentasi khusus, dan pengaturan tayangan slaid. Font setiap kata disimpan dengan namanya, sehingga komputer yang tidak memiliki font tersebut menampilkan font lain.

Saat Anda membuka berkas .odp yang disimpan oleh JeffDeck, komentar beserta balasannya, animasi yang memiliki jenis standar (efek masuk, keluar, dan penekanan, dengan waktu mulai, jeda, durasi, nilai, dan penyembunyian setelah efek), efek buatan Anda yang bukan jenis standar (dipertahankan bersama waktunya, sehingga diputar sama seperti semula), suara yang diputar oleh efek, animasi per kata dan per huruf, jalur gerak (jalur yang Anda gambar disimpan hingga empat desimal pada slaid, dan jalur yang juga berputar atau membesar ikut disimpan), efek yang mulai saat Anda mengklik objek, efek pada paragraf tunggal, presentasi khusus, serta cara tayangan diputar kembali seperti semula: sebagai presenter, jendela, atau kios, berulang, animasi dan pengaturan waktu aktif atau tidak, slaid pertama yang ditampilkan, dan presentasi khusus yang diputar. Beberapa hal tidak kembali, dan JeffDeck memberi tahu Anda mana saja saat Anda menyimpan: efek yang mengubah warna, warna pena dan penunjuk laser, pilihan narasi dan bilah gulir, slaid terakhir dari suatu rentang, serta tanda "selesai" pada komentar. Saat Anda membuka berkas dari program lain, JeffDeck mempertahankan animasi yang memiliki padanannya, dan pesan setelah pembukaan menghitung animasi yang dikeluarkan.

Berkas .odp tidak memiliki tempat untuk beberapa hal. JeffDeck mencantumkannya setelah penyimpanan, dalam pesan di bagian bawah jendela:

- **Bagan, diagram, dan persamaan** disimpan sebagai gambar. Anda dapat melihatnya, tetapi tidak dapat mengedit angka atau bagiannya dalam berkas .odp.
- **Bagian** tidak disimpan.
- **Bevel dan bayangan dalam** dikeluarkan, begitu pula cahaya dan pantulan pada kata. Bayangan pada kata tetap dipertahankan. Pantulan pada bentuk, garis bergradasi, garis dua atau tiga goresan, serta ukuran bayangan dipertahankan dengan cara yang hanya dibaca JeffDeck. Program lain menampilkan bentuk tanpa pantulan, garis dengan warna pertamanya, satu goresan saja, dan bayangan dengan ukuran objek.
- **Efek animasi** yang mengubah warna dikeluarkan. Warna tempat objek diredupkan setelah efeknya juga dikeluarkan: efeknya tetap ada, dan objek mempertahankan warnanya sendiri. Klik pada film untuk menjeda atau memutarnya kembali dipertahankan. Demikian pula suara yang diputar efek, serta teks yang dianimasikan per kata atau per huruf.
- **Film atau suara yang ditautkan** dari berkas lain, tidak disimpan di dalam presentasi, tetap menyimpan alamatnya dan gambarnya di dalam berkas .odp. LibreOffice memutarnya jika dapat menemukan berkasnya. Film dan suara yang berada di dalam presentasi disimpan di dalam berkas .odp dan dapat diputar.

Simpan juga berkas .pptx Anda jika Anda masih membutuhkan hal-hal tersebut.

## Yang dipertahankan tetapi tidak ditampilkan

Beberapa bagian berkas adalah hal yang belum dapat ditampilkan atau diubah oleh JeffDeck. JeffDeck menyimpannya bersama slaidnya dan menuliskannya kembali saat Anda menyimpan, sehingga tidak hilang. Ini mencakup animasi, yang diputar dalam tayangan, film dan suara, yang belum diputar, dan efek transisi yang tidak memiliki bentuk di JeffDeck, yang diputar sebagai pudar. Bagan dan diagram ditampilkan seperti saat disimpan. Lihat [Selamat datang di JeffDeck](start).

## Terkait

- [Mendapatkan kembali pekerjaan yang belum disimpan](recover)
- [Layar Berkas](file-screen)
- [Menggunakan ulang slaid dari presentasi lain](reuse)
- [Cetak, PDF, dan gambar slaid](printing)
