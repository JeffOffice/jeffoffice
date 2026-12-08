# Surat massal, amplop, dan label
<!-- keywords: surat massal, gabung surat, cetak surat massal, mailings, surat massal, penerima, daftar alamat, surat formulir, label, amplop, bidang gabungan, blok alamat, baris salam, aturan, jika maka lainnya, lewati rekaman, rekaman berikutnya, pratinjau hasil, selesai dan gabungkan, direktori, pesan email, csv, xlsx, ods, vcard -->

**Surat massal** membuat banyak salinan dari satu surat, masing-masing berisi data orang yang berbeda. Anda menulis surat sekali saja. Anda menyimpan data orang-orang tersebut dalam sebuah **daftar**. JeffWrite memasukkan nama dan alamat orang pertama ke salinan pertama, orang kedua ke salinan kedua, dan seterusnya.

Alatnya terdapat pada tab **Surat Massal**. Untuk langkah demi langkah yang terpandu, klik **Surat Massal > Mulai Surat Massal > Panduan Cetak Surat Massal Langkah demi Langkah**.

## Pilih yang akan dibuat

Klik **Surat Massal > Mulai Surat Massal**, lalu pilih salah satu:

- **Surat**: satu salinan halaman untuk setiap orang. Setiap salinan dimulai di halaman baru.
- **Pesan Email**: satu pesan untuk setiap orang. Lihat "Mengirim pesan email" di bawah.
- **Amplop** dan **Label**: halaman yang dibuat khusus untuknya. Lihat bagian di bawah.
- **Direktori**: satu daftar untuk semua orang, tanpa pemisah halaman di antara mereka. Gunakan untuk daftar telepon atau katalog.
- **Hapus Jenis Gabungan** membuat dokumen kembali menjadi dokumen biasa.

JeffWrite menyimpan jenis penggabungan dan nama daftar di dalam berkas saat Anda menyimpannya. Ketika berkas dibuka kembali, penggabungan tetap ada.

## Pilih penerima Anda

**Penerima** adalah orang yang menerima salinan. Klik **Surat Massal > Pilih Penerima**:

- **Ketik Daftar Baru**: ketik orang-orangnya di jendela yang terbuka. Klik **Entri Baru** untuk setiap orang. JeffWrite kemudian menawarkan untuk menyimpan daftar sebagai berkas .csv.
- **Gunakan Daftar yang Ada**: pilih berkas yang sudah berupa daftar. Bisa berupa berkas .csv atau berkas teks dengan tab (satu baris untuk setiap orang, dan baris pertama berisi nama kolom), lembar kerja (.xlsx, .xls, atau .ods, dari JeffCrunch atau program lain), atau berkas kontak (.vcf).
- **Pilih dari Kontak**: pilih berkas kontak (.vcf). Sebagian besar buku alamat dan ponsel dapat menyimpan kontak mereka sebagai berkas tersebut.

Kemudian klik **Surat Massal > Sunting Daftar Penerima** untuk memeriksa daftar:

- Hapus centang pada baris untuk mengeluarkan orang tersebut.
- Klik judul kolom untuk mengurutkan.
- Ketik di **Saring penerima** untuk hanya menampilkan baris yang memuat kata Anda.
- **Bedakan penerima berdasarkan** memilih kolom yang membedakan satu orang dari yang lain, misalnya alamat email. Saat Anda membuka dokumen kembali dan daftar dibaca, orang yang Anda hapus centangnya akan tetap dikeluarkan, meskipun urutan daftar berbeda atau ada orang baru. Dengan **Letakkan dalam daftar**, mereka diingat berdasarkan nomor baris dalam berkas daftar, meskipun Anda mengurutkan atau menyaring baris di jendela ini. Jika daftar telah berubah sehingga cara ini tidak lagi cocok, JeffWrite memberi tahu Anda dan menyertakan semua orang yang tidak dapat dicocokkan. Dokumen menyimpan bentuk tersandi dari setiap alamat, bukan alamatnya sendiri, tetapi orang yang memiliki dokumen dan menebak sebuah alamat tetap dapat menguji tebakannya. **Periksa Dokumen** (Berkas > Info) menghapus catatan tentang siapa yang dikeluarkan.
- **Temukan Duplikat** menghapus centang pada data yang berulang.
- **Validasi Alamat** memberi warna pada baris yang tidak memiliki alamat atau yang kode posnya tampak salah.

## Masukkan data ke dalam surat

**Bidang gabungan** adalah tempat penampung. Bidang ini menampilkan nama kolom di antara tanda kurung sudut ganda, misalnya «Nama Depan». Di setiap salinan, bidang tersebut diganti dengan data orang yang bersangkutan.

Klik tempat data akan dimasukkan, lalu gunakan **Surat Massal > Tulis & Sisipkan Bidang**:

- **Sisipkan Bidang Gabungan** menampilkan kolom-kolom daftar Anda. Pilih salah satu.
  - **Kode Batang dari Bidang**, dalam daftar yang sama, memasukkan kode batang yang nilainya berasal dari sebuah kolom, misalnya nomor suku cadang atau ISBN 13 digit sebuah buku. Pilih kolomnya, lalu pilih jenisnya dan atur di jendela **Sisipkan Kode Batang** (apa pun yang Anda ketik di sana hanya contoh). Jendela ini hanya menawarkan apa yang dapat dimuat sebuah bidang: jenis, ukuran, tinggi batang, digit, dan tingkat QR. Jendela ini tidak menyertakan harga buku, add-on, karakter cek, dan latar belakang bersih, yang tidak dapat dinyatakan oleh bidang; ISBN buku adalah EAN-13. Di dokumen, bidang ini digambar sebagai kode batang, berupa contoh jenisnya sampai Anda menggabungkan. Untuk mengubah jenis atau tampilannya, klik dua kali bidang tersebut, atau klik kanan lalu pilih **Sunting Kode Batang**. Saat digabungkan, salinan setiap orang mendapat kode batang dengan nilainya sendiri, digambar sebagai gambar dalam baris, sehingga ikut tercetak dan disimpan ke PDF seperti gambar lainnya. Nilai hanyalah data: tanda kutip atau garis miring terbalik di dalamnya tidak mengubah apa pun. Jika nilai kosong, tidak ada kode batang. Jika sebuah kode tidak dapat memuat nilai (misalnya huruf pada EAN-13, atau lebih dari 500 karakter pada Code 128), salinan tersebut menampilkan pesan singkat dalam tanda kurung siku di tempatnya, dan salinan lain tidak terpengaruh. Satu penggabungan membuat paling banyak 2.000 kode batang, termasuk setiap nilai yang tidak dapat dimuat; gabungkan lebih sedikit orang jika muncul pesan bahwa terlalu banyak. Dalam `.docx` yang disimpan, bidang ini berupa bidang DISPLAYBARCODE dengan nama kolom di dalamnya, sehingga tetap tersimpan saat berkas disimpan dan dibuka kembali. Bidang yang berisi nilai ketikan atau berjenis yang tidak digambar JeffWrite (misalnya UPC-E) dibiarkan apa adanya. Penggabungan email memasukkan nilainya sebagai teks.
- **Blok Alamat** memasukkan alamat surat lengkap: nama, perusahaan, jalan, dan kota. Pilih baris yang Anda inginkan. Baris yang kosong dilewati. Anda juga dapat menyebutkan negara yang akan dihilangkan, misalnya negara Anda sendiri. **Pratinjau** menampilkan alamat orang pertama.
- **Baris Salam** memasukkan baris seperti "Yth. Dr. Fenwick,". Anda yang memilih katanya. Pilihan pertama, "Yth. Dr. Fenwick,", menggunakan gelar orang tersebut. Jika seseorang tidak memiliki gelar, yang digunakan adalah nama depan dan nama belakang, misalnya "Yth. Nora Pell,". Jika seseorang tidak memiliki nama, salam akan berbunyi lain, misalnya "Yth. Bapak/Ibu,", yang dapat Anda ubah.
- **Cocokkan Bidang** memberi tahu blok alamat dan baris salam kolom mana yang berisi setiap bagian, jika nama kolom Anda tidak biasa.

## Aturan

**Aturan** membuat salinan berbeda untuk sebagian orang. Klik **Aturan** lalu pilih salah satu:

- **Jika…Maka…Lainnya**: menampilkan satu teks saat sebuah kolom berisi nilai, dan teks lain saat tidak. Misalnya, jika Provinsi adalah "CA", tulis "Selamat datang kembali".
- **Lewati Rekaman Jika**: keluarkan seseorang jika sebuah kolom memenuhi uji yang Anda tetapkan, misalnya ketika nama belakang kosong.
- **Rekaman Berikutnya** dan **Rekaman Berikutnya Jika**: gunakan data orang berikutnya di tempat yang sama. Label menggunakan ini untuk menempatkan orang yang berbeda di setiap label.
- **Nomor Rekaman Gabungan** memasukkan nomor baris orang tersebut dalam daftar. **Urutan Gabungan #** menghitung salinan yang sudah dibuat.
- **Tanya** dan **Isian**: menanyakan sesuatu kepada Anda saat penggabungan selesai. Tanya menyimpan jawaban di bawah sebuah nama. Isian memasukkan jawaban ke dalam teks.
- **Atur Penanda**: memberi nama sebuah nilai. Referensi silang ke nama tersebut menampilkan nilainya.

## Pratinjau hasil

Klik **Surat Massal > Pratinjau Hasil**. Sebuah panel terbuka dan menampilkan halaman untuk satu orang. Gunakan **Rekaman Pertama**, **Rekaman Sebelumnya**, **Rekaman Berikutnya**, dan **Rekaman Terakhir** untuk berpindah antar orang, atau ketik sebuah nomor. **Temukan Penerima** melompat ke orang berikutnya yang memiliki kata Anda dalam salah satu data.

**Sorot Bidang Gabungan** memberi warna abu-abu pada bidang gabungan di halaman Anda agar Anda dapat melihat letaknya. Bidang lain, seperti nomor halaman, tidak diberi warna. Sorotan tampil di layar dan tidak pernah tercetak.

Dokumen Anda sendiri tidak berubah. **Periksa Kesalahan** memberi tahu Anda jika daftar tidak memiliki kolom untuk sebuah bidang, atau jika tidak ada orang yang disertakan.

## Selesaikan penggabungan

Klik **Surat Massal > Selesai & Gabungkan**:

- **Sunting Dokumen Individual** membuat dokumen baru berisi salinan setiap orang. Anda dapat mengubahnya sebelum mencetak.
- **Cetak Dokumen** membuat dokumen tersebut dan membuka halaman **Cetak**.
- **Simpan sebagai PDF** menyimpan setiap salinan dalam satu berkas PDF.
- **Kirim Pesan Email** membuat satu berkas pesan .eml untuk setiap orang, dalam folder yang Anda pilih. Pilih kolom yang berisi alamat email, lalu ketik subjek. JeffWrite tidak mengirimkannya. Buka berkas tersebut di program email Anda.
- **Simpan Masing-masing sebagai Berkas** membuat satu berkas untuk setiap orang, dalam folder yang Anda pilih, sebagai berkas .docx atau PDF. Beri nama berkas dengan kolom di dalam kurung kurawal, misalnya {Nama Belakang}, {Nama Depan}; nama yang dipakai dua kali akan diberi nomor. Sebuah kotak menampilkan nama depan dan jumlah berkas yang akan dibuat. Anda akan ditanya sebelum lebih dari 200 berkas, dan sekali jika berkas dengan nama yang sama sudah ada di folder. Klik **Batal** untuk berhenti di antara berkas: berkas yang sudah dibuat tetap ada; menutup jendela juga berakibat sama. Berkas yang merupakan tautan ke berkas lain akan diganti dengan berkas baru, dan berkas yang dituju tidak disentuh. Berkas-berkas tersebut hanya memuat surat untuk satu orang: tidak memuat daftar, lokasinya, atau siapa yang dikeluarkan. Satu penggabungan membuat paling banyak 100.000 berkas.

Orang yang Anda hapus centangnya dalam daftar akan dikeluarkan.

Berkas pesan hanya dibuat untuk orang yang alamatnya berupa satu alamat email. Jika sebuah alamat memuat dua (dipisahkan koma atau titik koma), memuat nama, atau tidak memiliki domain, orang tersebut tidak mendapat pesan, dan JeffWrite memberi tahu jumlahnya. Subjek yang panjang disimpan dalam beberapa bagian yang dirangkai kembali oleh program email.

Penggabungan menampilkan jendela kemajuan, dan **Batal** menghentikannya. Jika sebuah aturan menanyakan sesuatu (Tanya atau Isian), Anda ditanya setiap pertanyaan yang berbeda satu kali, hingga 20 pertanyaan. Setelah itu, sisanya memakai jawaban bawaan. Jika Anda membatalkan sebuah pertanyaan, seluruh penggabungan berhenti. Penggabungan akan berhenti dan memberi tahu Anda jika akan menghasilkan lebih dari 10.000 halaman, agar dokumen yang sangat panjang dengan daftar yang sangat panjang tidak memakan waktu berjam-jam. Gabungkan sebagian daftar setiap kali.

## Amplop

Klik **Surat Massal > Amplop**. Ketik alamat tujuan dan alamat pengirim Anda, lalu pilih ukuran amplop dari daftar. Ukuran ditampilkan menurut lebar dan tingginya. Klik **Tambahkan ke Dokumen** untuk meletakkan amplop di halamannya sendiri pada awal dokumen Anda, atau **Cetak** untuk mencetaknya. Halaman selebar sisi panjang amplop, cara yang paling umum digunakan printer untuk amplop.

Di bawah pilihan ukuran, tentukan cara amplop masuk ke printer Anda. **Tepi umpan** adalah tepi yang masuk lebih dulu, **Letakkan di baki** adalah posisinya (rapat ke kiri, di tengah, atau rapat ke kanan), dan **Muka** adalah sisi yang menghadap ke atas. Untuk tepi pendek yang masuk lebih dulu, **Putar halaman searah jarum jam** menentukan arah halaman diputar. Gambar di samping pilihan menunjukkan baki dari atas, amplop di dalamnya, dan panah untuk arah masuknya. Saat mencetak, halaman diputar agar sesuai: tepi panjang yang masuk lebih dulu mencetak halaman apa adanya (terbalik saat masuk dengan muka menghadap ke bawah), dan tepi pendek yang masuk lebih dulu mencetaknya dalam posisi miring. Letak amplop di baki hanya mengubah gambar sebagai pengingat: atur pemandu baki printer secara manual. Muka menghadap ke bawah memutar halaman setengah putaran lagi, jadi cetak satu amplop percobaan terlebih dahulu dan periksa arah alamat yang keluar. Pilihan Anda disimpan untuk amplop berikutnya, dan amplop yang ditambahkan ke dokumen mempertahankannya dalam berkas .docx dan .odt. Berkas .rtf tidak dapat menyimpannya: JeffWrite memberi tahu Anda saat Anda menyimpan berkas tersebut. Layar Cetak menampilkan amplop yang sudah diputar seperti hasil cetaknya, dan memberi tahu jika putarannya diabaikan karena halaman berbagi lembar, diskalakan ke ukuran kertas, diputar, atau berada dalam lipatan buku. Ekspor ke PDF tidak memutar amplop, karena PDF ditujukan untuk dibaca di layar; gunakan Cetak dan pilih berkas untuk mendapatkan halaman yang diputar. Setiap amplop diputar sesuai pilihan yang dibuat untuknya, sehingga satu dokumen dapat memuat amplop yang diumpankan dengan cara berbeda.

Untuk membuat amplop bagi penggabungan, klik **Surat Massal > Mulai Surat Massal > Amplop**. Setiap amplop memiliki blok alamat.

## Label

Klik **Surat Massal > Label**. Ketik alamatnya dan pilih lembar dari daftar. Lembar diberi nama menurut jumlah label dan ukuran setiap label. Jika lembar Anda tidak ada dalam daftar, pilih **Lembar sendiri** dan ketik ukurannya: berapa label ke samping dan ke bawah, ukuran satu label, ruang di atas dan di samping label pertama, serta jarak antarlabel.

- **Satu halaman penuh label yang sama** memasukkan alamat yang sama ke setiap label pada lembar.
- **Satu label** memasukkan alamat pada satu label saja, sehingga Anda dapat memakai lembar yang sudah terpakai sebagian. Tentukan baris dan kolomnya.

Klik **Dokumen Baru** untuk membuat dokumen yang dapat Anda lihat dan ubah, atau **Cetak** untuk mencetaknya.

Untuk membuat label bagi penggabungan, klik **Surat Massal > Mulai Surat Massal > Label**. Label pertama memiliki blok alamat, dan setiap label lainnya dimulai dengan aturan **Rekaman Berikutnya**. Jika Anda mengubah label pertama, klik **Perbarui Label** untuk menyalin perubahan ke semua label lainnya.

## Isi berkas

Jenis penggabungan, nama dan lokasi daftar, subjek, dan kolom email disimpan dalam berkas .docx Anda. Orang yang Anda hapus centangnya juga disimpan, sebagai kode singkat dari kolom yang Anda pilih, bukan nama atau alamat mereka (hanya berkas .docx yang menyimpannya; Periksa Kompatibilitas memberi tahu hal ini untuk jenis berkas lain). Pilihan Anda untuk Cocokkan Bidang juga disimpan. Daftar dibaca ulang dari berkasnya setiap kali. Jika berkas tidak berada di tempat semula, JeffWrite mencarinya di samping dokumen Anda, lalu meminta Anda memilihnya.

Sebuah daftar dapat memiliki hingga 1.000 kolom dan 4.000.000 sel secara keseluruhan, dan sebuah penggabungan menggunakan 100.000 orang pertama. Jika berkas memuat lebih banyak, JeffWrite menggunakan bagian yang muat dan memberi tahu Anda. Baris yang kosong seluruhnya tidak disertakan dalam daftar.

## Terkait

- [Menggunakan bidang](fields)
- [Mencetak](print)
- [Membuat dan mengubah tabel](tables)
