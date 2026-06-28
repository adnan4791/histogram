Plan untuk plot_lost_update_simd.py
file histogram_simd.csv terdiri dari 4 kolom, 401 baris.
baris pertama adalah header yang berisi mode, event, target_lost, dan measured.
100 baris pertama berisi pengukuran lost update dan miss ratio pada little cpu (mode little-cache)
100 baris kedua berisi pengukuran lost update dan instruction per cycle pada little cpu (mode little-instr).
100 baris ketiga berisi pengukuran lost update dan miss ratio pada big cpu (big-cache)
100 baris keempat berisi pengukuran lost update dan instruction per cycle pad big cpu (big-cache).
Hitung rata-rata target_lost mode little dengan cara menghitung 200 baris pertama kolom target_lost (mode little-cache + little-instr)
Hitung rata-rata target_lost mode big dengan cara menghitung 200 baris kedua kolom target_lost (mode big-cache + big-instr).
buat sub plot pertama yang menampilkan lost-update mode little dan lost-update mode big
kemudian hitung rata-rata kolom measured 100 baris pertama sebagai miss-little.
kemudian hitung rata-rata kolom measured 100 baris kedua sebagai instr-little.
kemudian hitung  rata-rata kolom measured 100 baris ketiga sebagai miss-big
kemudian hitung rata-rata kolom measured 100 baris keempat sebagai instr-big.
plot sub plot kedua dengan dual axis yaitu miss dan instr. tampilkan ke empat pada sub plot kedua ini dari miss-little, miss big, instr-big, instr-little.