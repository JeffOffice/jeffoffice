# Panel Format Shape dan tab Format Bentuk

<!-- keywords: format bentuk, format gambar, panel format, panel, format bentuk, ctrl+1, isian, isian solid, gradasi, titik henti gradasi, henti, isian gambar, tekstur, ubin, pola, garis, garis tepi, lebar, jenis gabungan, jenis garis putus-putus, jenis ujung, jenis sambungan, panah, panah awal, panah akhir, efek, bayangan, pantulan, cahaya, tepi lembut, ukuran, tinggi, rotasi, skala, kunci rasio aspek, posisi, kotak teks, margin, perataan vertikal, arah teks, pas, perkecil teks saat meluap, ubah ukuran bentuk agar pas dengan teks, tata letak teks, kolom, teks alternatif, judul, deskripsi, dekoratif, koreksi gambar, kecerahan, kontras, warnai ulang, hitam putih, transparansi, potong, isian bentuk, garis tepi bentuk, efek bentuk, alat gambar, ubah bentuk, edit titik, gabungkan bentuk, gabungan, kurangi, irisan, pecah, gaya bentuk, gaya cepat, gaya, warna tema, aksen, gaya seni teks, isian teks, garis tepi teks, efek teks, transformasi, huruf -->

Panel **Format Shape** adalah panel di sisi kanan jendela. Panel ini menampilkan tampilan objek yang Anda pilih, dan memungkinkan Anda mengubahnya. **Bentuk**, **kotak teks**, **garis**, dan **gambar** semuanya memakai panel ini. Panel memiliki halaman untuk isian dan garis, satu untuk efek, satu untuk ukuran dan posisi, dan untuk gambar, satu untuk warna gambar.

## Membuka dan menutup panel

- Pilih objek, lalu tekan **Ctrl+1**.
- Atau klik kanan objek lalu pilih **Format Shape…**. (Untuk gambar, tertulis **Format Picture…**.)
- Atau klik **Format Pane** pada tab **Format Bentuk**. Klik kedua akan menutupnya.
- Atau klik tombol kecil di pojok grup pada tab **Format Bentuk**. Pojok **Shape Styles** membuka halaman **Fill & Line**, dan pojok **Size** membuka halaman **Size & Properties**.

Untuk menutup panel, klik **×** di kanan atas, atau klik **Format Pane** lagi. JeffDeck mengingat apakah panel terbuka, sehingga panel akan terbuka dengan cara yang sama saat Anda memulai JeffDeck berikutnya.

## Cara kerja panel

- **Panel mengikuti pilihan Anda.** Klik objek lain dan panel menampilkan objek tersebut. Jika tidak ada yang dipilih, panel menyatakannya.
- **Beberapa objek sekaligus.** Pilih lebih dari satu objek dan perubahan berlaku untuk semuanya. Jika nilainya berbeda, kotak dibiarkan kosong. Ubah kotak dan setiap objek menerima nilai Anda. Setiap objek mempertahankan semua yang tidak Anda ubah. Misalnya, tiga bentuk dengan tiga warna berbeda tetap mempertahankan warnanya saat Anda mengubah transparansinya.
- **Setiap perubahan adalah satu langkah.** **Ctrl+Z** membatalkan satu perubahan. Saat Anda menyeret penggeser, objek mengikuti penunjuk Anda, dan seluruh seretan dihitung sebagai satu langkah. Langkah itu dihitung saat Anda melepaskan tombol. Angka yang Anda tahan dengan tombol panah bekerja dengan cara yang sama.
- **Grup** menerima isian, garis, atau efek untuk semua isinya. Ukuran dan posisinya tersendiri.
- **Objek yang dikunci** mempertahankan ukuran dan posisinya.

Tab tampil sebagai ikon di bagian atas: **Fill & Line**, **Effects**, **Size & Properties**, dan, jika Anda hanya memilih gambar, **Picture**. Arahkan kursor ke salah satunya untuk melihat namanya. Setiap halaman berupa kolom **bagian**. Klik nama bagian untuk melipat atau membukanya.

## Fill & Line

**Fill** adalah warna atau gambar di dalam bentuk. Pilih salah satu jenisnya:

- **No fill** membiarkan bagian dalam kosong.
- **Solid fill** adalah satu warna. **Color** membuka warna tema. **Transparency** menentukan seberapa banyak yang tampak di baliknya: 0% menyembunyikan apa yang ada di belakang, dan 100% menampilkan semuanya.
- **Gradient fill** memadukan beberapa warna. **Type** adalah **Linear** (sepanjang garis), **Radial** (dari tengah ke luar), **Rectangular**, atau **Path** (sepanjang garis tepi). Gradasi linear juga memiliki **Angle**: 0° berjalan dari kiri ke kanan, dan 90° berjalan dari atas ke bawah.
  - Bilah menampilkan warna-warnanya. Setiap penanda kecil di bawahnya adalah **titik henti**, tempat warnanya persis sesuai dengan yang Anda pilih. Klik penanda untuk memilihnya, lalu atur **Color**, **Position** dari 0% hingga 100%, dan **Transparency**-nya.
  - Seret penanda, atau tekan tombol panah **Kiri** dan **Kanan**, untuk memindahkannya. Tekan **Atas** dan **Bawah** untuk memilih penanda lain. **Add Stop** menambahkan titik baru di tengah antara titik itu dan titik berikutnya. **Remove Stop**, atau tombol **Delete**, menghapus titik yang dipilih. Gradasi selalu memiliki paling sedikit dua titik. Anda juga dapat mengklik dua kali bilah untuk menambahkan titik di tempat Anda mengklik.
- **Picture or texture fill** mengisi bagian dalam dengan gambar dari berkas. Klik **Insert…** dan pilih berkas. Centang **Tile picture as texture** untuk mengulang gambar di seluruh bentuk, pada **Scale** yang Anda atur. Biarkan kosong untuk meregangkan gambar agar pas. **Transparency** juga berfungsi di sini.
- **Pattern fill** adalah gambar kecil yang berulang, seperti garis-garis atau titik-titik. Klik salah satu dari 13 pola, lalu pilih warna **Foreground** (garisnya) dan warna **Background** (di antara garis-garisnya).

**Line** adalah garis tepi bentuk, atau garis itu sendiri. Pilih **No line**, **Solid line**, atau **Gradient line**. Garis gradasi memadukan warna sepanjang garisnya. Kemudian atur:

- **Color** dan **Transparency**, atau titik henti gradasinya.
- **Width**, dalam poin. Satu poin adalah 1/72 inci.
- **Compound type**: satu garis, atau dua atau tiga garis berdampingan, tebal dan tipis.
- **Dash type**: padat, titik-titik, atau garis putus-putus.
- **Cap type**: bentuk ujung garis: **Flat** berhenti di ujung, **Round** menambahkan setengah lingkaran, dan **Square** menambahkan setengah persegi.
- **Join type**: bentuk sudut: **Round**, **Bevel** (dipotong), atau **Miter** (runcing).
- **Begin arrow type**, **Begin arrow size**, **End arrow type**, dan **End arrow size**, untuk garis yang memiliki ujung. Garis tepi bentuk tidak memiliki ujung, sehingga pengaturan ini hanya tampil saat garis dipilih.

## Effects

**Efek** adalah tampilan tambahan di sekitar objek. Setiap bagian memiliki kotak untuk mengaktifkannya, daftar **Presets** sebagai titik awal, dan kotak untuk mengubahnya. Pratetapan hanya mengatur kotak-kotak tersebut. Anda dapat mengubah semuanya setelahnya.

- **Shadow**: salinan gelap di belakang objek. **Color** dan **Transparency** sama seperti pada isian. **Size** membuat bayangan lebih besar atau lebih kecil dari objek, dihitung dari tengah objek. **Blur** melembutkan tepinya. **Angle** menentukan arah jatuhnya bayangan (0° ke kanan, 90° ke bawah), dan **Distance** menentukan jaraknya.
- **Reflection**: salinan terbalik yang memudar di bawah objek. **Transparency** adalah seberapa pudar pantulan di awal. **Size** adalah seberapa jauh pantulan memudar ke bawah. **Distance** adalah jarak antara objek dan pantulannya. **Blur** melembutkan pantulan.
- **Glow**: lingkaran warna lembut di sekeliling objek. **Color**, **Size**, dan **Transparency**.
- **Soft Edges**: memudarkan tepi objek ke apa pun yang ada di belakangnya. **Size** adalah lebar pemudaran.

## Size & Properties

**Size**:

- **Height** dan **Width** dinyatakan dalam satuan yang Anda pilih di opsi (misalnya inci). Anda dapat mengetik satuan lain, seperti **2 cm**.
- **Rotation** memutar objek, dalam derajat. **More Rotation Options**, di menu **Arrange**, membuka halaman ini.
- **Resize from** memilih titik objek yang tetap di tempatnya saat Anda mengetik **Height** atau **Width** baru: sudut, tengah sisi, atau **Center**. Awalnya **Top left**. Pilihan ini hanya berlaku pada halaman ini dan tidak disimpan dalam berkas.
- **Scale height** dan **Scale width** adalah persen. Untuk gambar, 100% adalah ukuran gambar di dalam berkasnya. Untuk objek lain, nilai 100% berarti objek akan membesar atau mengecil sesuai persen yang Anda ketik.
- **Lock aspect ratio** menjaga proporsi: lebar baru akan mengubah tinggi agar sesuai, dan sebaliknya. Gambar awalnya dalam keadaan aktif. Pengaturan ini juga menentukan apakah menyeret sudut akan menjaga proporsi. Tahan **Shift** saat menyeret untuk melakukan kebalikannya.

**Position**: **Horizontal position** dan **Vertical position** menentukan letak objek, diukur dari sudut kiri atas slaid. **Position from** memilih apa yang diukur: **Top left corner** objek atau **Center**-nya. Angka yang Anda ketik menempatkan titik itu di sana. Pilihan ini hanya mengubah isi kotak; objek dan berkas yang disimpan tetap sama.

**Text Box** tampil untuk kotak teks dan bentuk, dan mengatur semua yang dipilih:

- **Vertical alignment** menempatkan teks di atas, di tengah, atau di bawah. Pilihan **Centered** juga menempatkan blok teks di tengah kotak.
- **Text direction** memutar seluruh teks seperempat putaran. Pengaturan ini untuk kotak teks dan bentuk yang berisi kata.
- **Fit** menentukan apa yang terjadi saat teks melebihi ruang: **Leave the text as it is** membiarkan teks meluap, **Shrink the text to fit the shape** memperkecil huruf, dan **Make the shape fit the text** membuat kotak lebih tinggi atau lebih pendek. Setiap pilihan diterapkan ke kotak dan bentuk yang dapat menerimanya.
- **Left margin**, **Right margin**, **Top margin**, dan **Bottom margin** adalah ruang antara tepi dan teks.
- **Wrap text in shape**: saat aktif, baris teks akan patah di tepi. Saat nonaktif, baris terus berjalan sampai Anda menekan Enter.
- **Columns** dan **Spacing** mengatur jumlah kolom teks dan jarak di antaranya.
- **Text Options…** membuka kotak yang sama di setiap program JeffOffice, dengan semua pengaturan ini dalam satu tempat. Anda juga dapat membukanya dari **Home > Paragraph**, atau dengan mengklik kanan kotak, di mana **Text Fit** adalah menu cepat untuk pilihan pas.

Kotak ini memiliki pilihan yang sama, dan menampilkan kosong jika kotak yang dipilih tidak sepakat. Semua yang Anda atur adalah satu langkah yang dapat dibatalkan.

**Alt Text** untuk orang yang tidak dapat melihat slaid. Pembaca layar akan membacakannya.

- **Title** adalah nama singkat.
- **Description** menjelaskan apa yang ditampilkan objek atau mengapa objek itu ada. Tekan **Tab** atau klik di luar untuk menyimpan yang Anda ketik.
- **Mark as decorative** untuk objek yang hanya menambah tampilan, seperti garis di bawah judul. Pembaca layar akan melewatinya. JeffDeck tidak meminta deskripsi untuknya.

## Picture

Saat hanya gambar yang dipilih, halaman **Picture** menampilkan:

- **Brightness** dan **Contrast** membuat gambar lebih terang atau lebih gelap, dan membuat bagian terang dan gelap lebih berbeda atau lebih mirip.
- **Recolor** dapat membuat gambar menjadi **Grayscale**, atau **Black and White**. **Black and white level** menentukan seberapa terang suatu titik harus agar menjadi putih.
- **Saturation** membuat warna lebih kuat atau lebih lemah: -100% berarti abu-abu, 0% membiarkan warnanya apa adanya, dan 100% adalah yang paling kuat.
- **Transparency** membiarkan apa yang ada di belakang gambar terlihat.
- **Crop** menunjukkan letak seluruh gambar di dalam bingkainya. **Picture width** dan **Picture height** adalah ukuran seluruh gambar. **Offset X** dan **Offset Y** menggeser gambar dari tengah bingkai. Bagian di luar bingkai dipotong, tetapi tetap disimpan. Untuk pegangan yang dapat diseret, gunakan **Crop** pada tab **Format Gambar**.

Perubahan ini tidak pernah mengubah data gambar. Perubahan disimpan di sampingnya.

## Tab Format Bentuk

Tab **Format Bentuk** tampil saat bentuk, kotak teks, garis, atau sekelompok dari semuanya dipilih. Tab ini hilang saat Anda memilih gambar, tabel, atau tidak ada yang dipilih.

- **Shapes** memiliki **Change Shape**. Perintah ini memberi bentuk yang Anda pilih bentuk lain dari daftar di **Sisipkan > Bentuk**. Teks, isian, garis, efek, posisi, dan ukurannya tetap sama. Pegangan kuning bentuk kembali ke pegangan milik bentuk baru, dan titik yang Anda geser secara manual diganti. Perintah ini hanya untuk bentuk, bukan untuk kotak teks, garis, atau gambar. Ini adalah satu langkah, sehingga **Ctrl+Z** mengembalikan bentuk lama.
- **Shape Styles** dimulai dengan galeri tampilan siap pakai, dan memiliki **Shape Fill**, **Shape Outline**, dan **Shape Effects**.
  - **Galeri** memiliki empat baris: **Outline Only** (garis, tanpa isian), **Subtle Effect**, **Moderate Effect**, dan **Intense Effect** (masing-masing berupa isian dengan garis, dan dua yang terakhir dengan bayangan, makin kuat ke bawah). Setiap baris memiliki enam kotak, satu untuk setiap dari enam warna aksen tema Anda. Arahkan kursor ke kotak untuk melihat namanya, dan klik untuk memberi setiap bentuk yang dipilih tampilan itu. Ini adalah satu langkah.
  - Gaya berasal dari tema: isian, garis, dan bayangannya adalah milik tema, dalam aksen yang Anda pilih. Kotak yang sama tampak berbeda di tema lain, dan kotak menampilkan hasil yang akan diberikannya dalam tema yang sedang Anda gunakan. Bentuk mengingat gaya apa yang dimilikinya. Gaya juga mengatur warna kata di dalam bentuk, kecuali kata yang Anda beri warna sendiri.
  - **Shape Fill**, **Shape Outline**, dan **Shape Effects** masing-masing membuka menu pilihan di atas, sehingga Anda tidak perlu panel untuk pilihan yang umum. Ketiganya mengubah satu bagian gaya dan membiarkan bagian lainnya. Pilihan terakhir pada tiap menu, seperti **More Fill Options…**, membuka panel pada halaman yang tepat.
  - **Shape Fill**: warna tema, **No Fill**, **More Fill Colors…**, **Picture…**, dan **Gradient** (enam tampilan awal).
  - **Shape Outline**: warna, **No Outline**, **Weight**, **Dashes**, dan **Arrows**.
  - **Shape Effects**: **Shadow**, **Reflection**, **Glow**, dan **Soft Edges**, masing-masing dengan pratetapannya.
- **Text Art Styles** mengubah huruf pada kata di dalam bentuk atau kotak teks, dan Seni Teks. Saat Anda mengetik di dalam kotak, perintah ini mengubah kata yang Anda pilih. Saat Anda memilih kotaknya sendiri, perintah ini mengubah seluruh katanya. Saat Anda memilih Seni Teks, perintah ini mengubah Seni Teks. Perintah ini nonaktif untuk objek yang tidak memiliki kata.
  - **Galeri** memiliki gaya yang sama dengan **Sisipkan > Seni Teks**. Pada kata di dalam bentuk, sebuah gaya memberi huruf isian, garis tepi, dan bayangannya, dan membiarkan font tetap. Pada Seni Teks, gaya memberi seluruh gaya (termasuk font dan lengkungnya), dan mempertahankan kata serta ukurannya.
  - **Text Fill**: warna tema, **No Fill** (huruf kosong, sehingga hanya garis tepi yang tampak), **More Fill Colors…**, dan **Gradient** (enam tampilan awal, dimulai dari warna huruf saat ini).
  - **Text Outline**: warna, **No Outline**, **More Outline Colors…**, dan **Weight**. Garis tepi awalnya selebar satu poin.
  - **Text Effects**: **Shadow**, **Reflection**, dan **Glow**, masing-masing dengan pratetapannya, dan **Transform**. Setiap efek yang Anda tambahkan tetap berdampingan dengan efek lainnya. **Transform** melengkungkan Seni Teks menjadi busur, lingkaran, gelombang, dan lainnya. Kata di dalam bentuk tidak dilengkungkan, sehingga perintah ini nonaktif untuknya.
- **Accessibility** memiliki **Alt Text**. Perintah ini membuka panel pada bagian **Alt Text**, dengan kursor berada di kolom deskripsi.
- **Size** memiliki kotak **Height** dan **Width**. Ketik angka untuk mengubah ukuran setiap objek yang dipilih.
- **Format** memiliki **Format Pane**, yang membuka dan menutup panel.

Setiap pilihan dalam menu adalah satu langkah, seperti perubahan di panel.

## Mengubah bentuk dan menggabungkan bentuk

- **Edit Points** (di **Shapes**) menampilkan kotak putih pada setiap titik garis tepi bentuk yang dipilih. Seret titik untuk memindahkannya. **Ctrl**+klik titik untuk menghapusnya, atau **Ctrl**+klik tepi untuk menambahkan titik. **Shift**+klik menempatkan titik sendiri pada bentuk agar konektor dapat menempel padanya, atau menghapus titik tersebut. Tekan **Esc**, atau klik di luar bentuk, saat selesai; memulai presentasi slaid atau Tampilan Baca juga mengakhirinya. Perubahan pertama menjadikan bentuk sebagai bentuk bebas. Setiap perubahan adalah satu langkah Urungkan, dan lubang pada bentuk tetap menjadi lubang.
- **Merge Shapes** (di **Shapes**) mengubah dua bentuk atau lebih pada slaid menjadi bentuk baru. **Union** membuat satu bentuk dari semua area yang dicakup bentuk-bentuk tersebut. **Combine** menyimpan bagian yang hanya dicakup salah satu bentuk dan memotong bagian yang saling tumpang tindih. **Subtract** menghilangkan bentuk lain dari bentuk yang Anda pilih pertama. **Intersect** hanya menyimpan bagian yang dicakup semua bentuk. **Fragment** memotong bentuk-bentuk menjadi setiap potongan yang dihasilkan.

Bentuk baru memiliki isian, garis, efek, tautan, dan animasi dari bentuk yang Anda pilih pertama, dan berada di tempat bentuk lama. Bentuk lama dihapus, begitu pula animasinya. Teks di dalam bentuk dihapus, dan jika lebih dari satu bentuk memiliki teks, Anda akan ditanya terlebih dahulu. Anda dapat menggabungkan hingga 64 bentuk sekaligus. Perintah ini nonaktif untuk bentuk di dalam grup (pilih seluruh grup) dan untuk lebih dari 64 bentuk. Penggabungan yang menghasilkan lebih dari 256 potongan, atau memakan waktu terlalu lama, ditolak dengan pesan. Penggabungan yang memakan waktu berjalan di latar belakang, dengan kotak tempat Anda dapat mengklik **Cancel**. Bentuk gabungan adalah bentuk bebas, sehingga Edit Points dapat mengubah bentuknya, dan bentuk disimpan dalam berkas `.pptx` dan `.odp` seperti bentuk lainnya.

## Menggunakan keyboard

- **Ctrl+1** membuka panel, dan keyboard berpindah ke tab-tabnya. Gunakan tombol panah **Kiri** dan **Kanan** untuk berpindah antartab, dan **Tab** untuk melanjutkan ke bagian dan kotak.
- **Spasi** atau **Enter** pada nama bagian akan melipat atau membukanya.
- Pada kotak angka, **Atas** dan **Bawah** mengubah angka sedikit. Ketik angka dan tekan **Enter** untuk menetapkannya.
- **Esc** mengembalikan keyboard ke slaid.

## Dalam berkas

Berkas .pptx menyimpan semua pengaturan di atas. Berkas .odp juga menyimpannya, tetapi tidak memiliki tempat untuk beberapa di antaranya, sehingga JeffDeck menuliskannya dengan cara yang hanya dapat dibaca JeffDeck: garis dengan gradasi, garis dengan dua atau tiga goresan, pantulan, ukuran bayangan, kunci rasio aspek, kolom, tanda dekoratif, dan gaya yang dimiliki bentuk. Untuk huruf, yang disimpan adalah isian gradasi, garis tepi, cahaya, pantulan, blur bayangan, dan huruf kosong. Program lain yang membuka berkas .odp tersebut menampilkan garis dalam warna pertamanya, sebagai garis tunggal, dan tanpa pantulan, serta menampilkan huruf secara biasa, dalam satu warna, dengan bayangan tanpa blur. JeffDeck mengembalikan semuanya. Isian pola disimpan sebagai warna arsiran atau warna padat terdekat, dan tingkat hitam putih gambar tidak disimpan dalam berkas .odp.

Gaya disimpan dalam berkas .pptx dengan cara yang juga digunakan program lain. Bentuk menyatakan bagian tema mana yang dipakainya (garis, isian, bayangan, dan warna teks, masing-masing dalam warna aksen), dan pengaturannya sendiri hanya memuat apa yang Anda ubah setelahnya. Jadi, bentuk yang Anda ubah tetap mempertahankan perubahan Anda, dan bentuk yang tidak Anda ubah tampil sesuai tema, di mana pun berkas dibuka. Bentuk dalam berkas yang Anda buka juga mempertahankan gayanya dengan cara yang sama. Garis tepi dan isian gradasi huruf juga disimpan dalam berkas .pptx.

## Terkait

- [Bentuk, gambar, tabel, dan Seni Teks](objects)
- [Mengetik dan memformat teks](text)
- [Tab Beranda](tab-home)
- [Menggunakan JeffDeck dengan keyboard](keyboard)
