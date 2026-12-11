# Sisipkan dan hapus baris, kolom, dan sel
<!-- keywords: sisipkan sel yang dipotong, sisipkan sel yang disalin, geser ke kanan, geser ke bawah, sisipkan, hapus, buang, baris, kolom, sel, geser, pindahkan, tambah, kosong, Ctrl+plus, Ctrl+minus, klik kanan, judul, urungkan, referensi, #REF!, rumus, nama, digabungkan, tabel, larik, tepi -->

Anda dapat menambahkan baris, kolom, atau sel kosong di tengah data, serta menghapus baris, kolom, atau sel. Semua yang ada di bawah atau di samping akan bergeser untuk memberi ruang atau menutup celah, dan rumus yang mengacu ke sel yang berpindah tetap mengacu ke sel tersebut.

## Menyisipkan

1. Pilih nomor baris, huruf kolom, atau sel tempat Anda ingin menambahkan yang baru. Untuk menambahkan tiga baris, pilih tiga baris.
2. Tekan **Ctrl dan tombol plus** (**Ctrl dan tombol minus** untuk menghapus), atau pilih **Beranda > Sisipkan**, atau klik kanan pilihan Anda lalu pilih **Sisipkan**.

Jika yang dipilih adalah seluruh baris atau kolom, baris atau kolom baru langsung disisipkan sekaligus, di atas baris atau di sebelah kiri kolom. Jika yang dipilih adalah sel, sebuah jendela kecil menanyakan bagaimana sel setelahnya harus bergeser:

- **Geser sel ke kanan** atau **Geser sel ke bawah** hanya memindahkan sel di kolom (atau baris) pilihan Anda, dan membiarkan bagian lain lembar tetap di tempatnya.
- **Seluruh baris** atau **Seluruh kolom** menambahkan baris atau kolom utuh.

## Menyisipkan sel yang dipotong atau disalin

Untuk menempatkan sel yang Anda potong atau salin di antara sel lain, bukan menimpanya, potong atau salin dulu sel tersebut (**Ctrl+X** atau **Ctrl+C**). Lalu pilih sel tempat sel itu akan ditempatkan, dan gunakan **Beranda > Sisipkan > Sisipkan Sel yang Dipotong atau Disalin**. Perintahnya berbunyi **Sisipkan Sel yang Dipotong** atau **Sisipkan Sel yang Disalin** setelah ada yang bisa ditempatkan. Anda juga dapat klik kanan sel tersebut lalu memilih perintah itu. Sebuah jendela kecil akan menanyakan apakah sel yang sudah ada harus **digeser ke kanan** atau **digeser ke bawah** untuk memberi ruang.

Tombol **Sisipkan** dan **Ctrl dan tombol plus** (juga **Ctrl+Shift dan tombol plus**) melakukan hal yang sama, tetapi hanya jika maksudnya sudah jelas:

- ketika sel **dipotong** dan potongan itu masih menunggu (ditandai dengan batas putus-putus) di lembar asalnya, dan
- ketika sel **disalin** dan Anda belum mengubah apa pun sejak itu (tidak ada pengetikan, pengeditan lain, atau Urungkan maupun Ulangi).

Dalam kasus lain, tombol dan tombol pintas menyisipkan sel kosong seperti biasa. Setelah Anda mengubah sesuatu, salinan tetap tersedia untuk **Tempel** dan untuk perintah di menu. **Esc** mengakhiri pemotongan atau penyalinan: batas putus-putusnya hilang, dan tombol serta tombol pintas kembali menyisipkan sel kosong. Jika sel dipotong di satu lembar dan Anda menekan tombol pintas di lembar lain, sel kosong yang akan disisipkan; perintah di menu memberi tahu bahwa sel yang dipotong hanya dapat ditempatkan di antara sel lain pada lembar asalnya. Jika yang dipilih adalah seluruh baris atau kolom, perintah ini tidak aktif, dan Sisipkan menambahkan baris atau kolom seperti sebelumnya.

- Sel yang dipotong **dipindahkan**: mereka meninggalkan tempat lamanya, dan apa pun yang menunjuk ke sel tersebut akan mengikutinya. Hasilnya sama dengan menahan **Shift** sambil menyeret batas pilihan. Semuanya diproses sekaligus: jika ada bagian yang ditolak, tidak ada yang berubah.
- Sel yang disalin **ditempatkan** sebagai salinan, seperti yang akan dilakukan **Tempel** (sesuai yang diatur di **Atur Tempel Default**, dan dengan rumus yang disesuaikan dengan tempat barunya). Salinan tetap siap, sehingga Anda dapat menempatkannya lagi di tempat lain.
- Sel hanya ditempatkan satu kali, di sel kiri atas dari yang Anda pilih, meskipun Anda memilih lebih banyak sel daripada yang Anda salin.
- Jika daftar difilter, sel akan masuk ke baris yang terlihat, seperti saat menempel, dan ruang yang dibuat juga mencakup baris yang disembunyikan filter di antaranya. Baris yang Anda sembunyikan secara manual diperlakukan seperti baris lainnya.
- Setiap langkah ini dapat diurungkan. Sel yang dipotong hanya dapat ditempatkan di antara sel lain pada lembar asalnya. Untuk memindahkannya ke lembar lain, gunakan **Tempel**.
- Sel tidak dapat disisipkan ke dalam dirinya sendiri (sel yang dipotong dari A3:A4 tidak dapat disisipkan di antara A3 dan A4), dan lembar yang dilindungi akan menolaknya. JeffCrunch memberi tahu alasannya dan tidak mengubah apa pun.

## Menghapus

Pilih apa yang ingin Anda hapus, lalu tekan **Ctrl dan tombol minus**, atau pilih **Beranda > Hapus**. Jika yang dipilih adalah sel, jendela akan menanyakan apakah sel harus **digeser ke kiri**, **digeser ke atas**, atau apakah **seluruh baris** atau **seluruh kolom** dihapus. Penghapusan adalah satu langkah, dan **Urungkan** mengembalikan semua yang dihapus, termasuk rumusnya.

## Yang mengikuti

Rumus yang mengacu ke sel yang berpindah akan mengacu ke sel tersebut di tempat barunya. Contoh: di B1 Anda punya **=SUM(A1:A5)**. Jika Anda menyisipkan baris di atas baris 3, rumusnya menjadi **=SUM(A1:A6)**, karena rentangnya bertambah untuk memuat baris baru. Jika Anda menghapus baris 3, rumusnya menjadi **=SUM(A1:A4)**. Rumus yang menunjuk ke sel yang Anda hapus akan menampilkan **#REF!**, yang berarti sel yang dibutuhkannya sudah tidak ada. **Urungkan** mengembalikan sel dan rumus tersebut.

Hal berikut juga mengikuti sel: rumus di semua lembar, nama (seperti area cetak dan judul cetak), sel yang digabung, sel yang menjadi sasaran aturan validasi dan format bersyarat, tabel, bagan, gambar, catatan, hiperlink, dan pemisah halaman.

## Yang tidak dapat dilakukan

- Sel tidak dapat disisipkan atau dihapus pada sebagian **rumus larik** atau tabel data. Pindahkan seluruhnya, atau biarkan saja. Sel yang dibaca tabel data sebagai masukannya juga tidak dapat dihapus.
- **Tabel pivot** bergerak bersama sel di sekitarnya: baris, kolom, atau sel yang disisipkan atau dihapus di atasnya atau di sebelah kirinya akan mendorongnya, bersama filter di atasnya, dan data sumbernya ikut bergeser. Tabel pivot tidak dapat diubah sebagian, sehingga JeffCrunch menolak dan memberi tahu Anda jika sisipan atau hapusan akan memotong tabel pivot, mengambil sebagian darinya, atau mendorongnya keluar lembar, dan jika sel dipotong dari atau ditempatkan ke dalamnya. Gunakan baris atau kolom di sebelahnya, atau pilih **Pindahkan Tabel Pivot…** terlebih dahulu. Tabel pivot diubah dengan perintah pada tab **Tabel Pivot** (segarkan, ubah sumber data, bidang, dan tata letak), bukan dengan mengetik di selnya.
- **Tabel** tidak dapat dipotong di tengah: Anda tidak dapat menyisipkan kolom di dalamnya, dan Anda tidak dapat menghapus baris judulnya atau seluruh barisnya. Sisipkan atau hapus baris di dalamnya, atau ubah sel di sekitarnya.
- **Lembar yang dilindungi** tidak dapat disisipi atau dihapus barisnya, kolomnya, atau selnya. Untuk melakukannya, pilih Hapus Perlindungan Lembar pada tab Tinjau.
- Sel di ujung lembar yang berisi sesuatu tidak dapat didorong keluar dari tepi. Hapus dulu sel tersebut.
- Setelah Anda menyimpan, **Urungkan** tetap dapat membatalkan hal-hal yang Anda lakukan sebelumnya, termasuk baris dan kolom yang Anda sisipkan (penyimpanan berikutnya akan menghapusnya lagi). Yang tidak dapat dikembalikan adalah baris, kolom, atau sel yang sudah **dihapus**: berkas yang tersimpan sudah kehilangan isinya, sehingga **Urungkan** berhenti pada penghapusan terakhir yang sudah Anda simpan, dan baris di bagian bawah jendela akan memberi tahu hal itu saat Anda menyimpan.
- Langkah yang memindahkan atau menghapus sel sangat banyak sehingga **Urungkan** tidak dapat menyimpannya (lebih dari sekitar 128 MB) akan menanyakan terlebih dahulu, seperti yang dilakukan program lembar kerja yang biasa digunakan: "Ini tidak dapat dibatalkan." Jika Anda melanjutkan, langkah itu dilakukan, dan **Urungkan** tidak akan kembali melewatinya atau apa pun yang terjadi sebelumnya.
