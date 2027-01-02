/* SPDX-License-Identifier: MIT
   Explanations and start-up. */
'use strict';
/* key: [Malay title, Malay text, English title, English text] */
const INFO = {
  motion: ['Gerakan', 'Turun naik amplitud CSI (sisihan piawai 2 saat). Garis putus ialah ambang yang dikira daripada hingar kawasan tenang, dan hanya wujud selepas kalibrasi.', 'Motion', 'Fluctuation of CSI amplitude (2 s standard deviation). The dashed line is the threshold derived from quiet-area noise; it exists only after calibration.'],
  hours: ['Kehadiran 24 jam', 'Peratus saat setiap jam yang ada kehadiran dikesan. Disimpan dalam RAM dan hilang apabila peranti dimulakan semula.', 'Presence, 24 h', 'Share of each hour with presence detected. Held in RAM and lost on restart.'],
  links: ['Pautan', 'Setiap peranti Cvismo mengukur satu pautan radio dengan router.', 'Links', 'Each Cvismo device measures one radio link to the router.'],
  events: ['Kejadian', 'Sehingga 32 kejadian sejak peranti dihidupkan, termasuk nod disambung dan terputus.', 'Events', 'Up to 32 events since power on, including nodes going online and offline.'],
  physics: ['Metrik pautan', 'Dikira pada ESP32. Baris berlabel anggaran mempunyai ralat besar. Tanda -- bermakna data tidak mencukupi.', 'Link metrics', 'Computed on the ESP32. Rows marked estimate have large errors. -- means not enough data.'],
  sandbox: ['Sandbox 3D', 'Bilik ialah lukisan anda, bukan hasil imbasan. Warna pautan daripada ukuran: hijau tenang, kuning gerakan melebihi ambang, merah kehadiran, ungu rakaman, kelabu putus-putus tiada data. Zon Fresnel ialah model fizik daripada kedudukan yang anda lukis, bukan medan radio sebenar. Tiada orang dilukis kerana kedudukannya tidak diukur. Mod Simulasi mengandaikan kehilangan tetap bagi setiap halangan dan mengabaikan pantulan.', '3D Sandbox', 'The room is your drawing, not a scan. Link colour comes from measurements: green quiet, amber motion above threshold, red presence, purple recording, dashed grey no data. The Fresnel zone is a physics model from the positions you drew, not the real radio field. No people are drawn because their position is not measured. Simulation mode assumes a fixed loss per obstacle and ignores reflections.'],
  editor: ['Editor', 'Tambah objek, kemudian ubah kedudukan dengan nombor atau butang Alih objek. Lukisan disimpan dalam pelayar; tekan Simpan ke peranti untuk berkongsi dengan telefon lain.', 'Editor', 'Add objects, then position them with the numbers or the Move objects button. The drawing is kept in this browser; press Save to device to share it with other phones.'],
  facts: ['Lukisan berbanding radio', 'Jarak lukisan datang daripada kedudukan anda. Anggaran RSSI boleh tersasar dua kali ganda. Laluan dipotong dikira secara geometri daripada lukisan, bukan dikesan oleh radio.', 'Drawing compared with radio', 'The drawing distance comes from your positions. The RSSI estimate can be wrong by a factor of two. Blocking objects are found by geometry from the drawing, not detected by radio.'],
  amp: ['Amplitud', 'Garis: purata 128 bingkai terkini bagi 52 subcarrier. Jalur: minimum hingga maksimum. Setiap bingkai dinormalkan dengan puratanya.', 'Amplitude', 'Line: mean of the latest 128 frames for 52 subcarriers. Band: minimum to maximum. Each frame is normalised by its own mean.'],
  phase: ['Fasa', 'Fasa bingkai terkini selepas dibuka lilitan dan garis lurus (ralat masa dan frekuensi) dibuang.', 'Phase', 'Phase of the latest frame after unwrapping and removing the straight line caused by timing and frequency offset.'],
  water: ['Air terjun CSI', 'Amplitud setiap subcarrier mengikut masa, paling baharu di atas.', 'CSI waterfall', 'Amplitude of each subcarrier over time, newest at the top.'],
  pdp: ['Profil lengah', 'Songsangan Fourier CSI. Lebar jalur 20 MHz hanya membezakan kira-kira 50 ns (15 m), jadi ia tidak memisahkan pantulan dalam bilik kecil.', 'Delay profile', 'Inverse Fourier transform of CSI. A 20 MHz band resolves only about 50 ns (15 m), so it cannot separate reflections in a small room.'],
  corr: ['Korelasi', 'Sejauh mana subcarrier berubah bersama. Kuning: bersama; ungu: berlawanan.', 'Correlation', 'How subcarriers change together. Yellow: together; purple: opposite.'],
  spec: ['Spektrum turun naik', 'FFT 128 titik bagi amplitud CSI, dijumlahkan merentas subcarrier. Ia frekuensi perubahan saluran, bukan frekuensi radio.', 'Fluctuation spectrum', '128-point FFT of CSI amplitude summed over subcarriers. It is how fast the channel changes, not a radio frequency.'],
  doppler: ['Spektrogram Doppler', 'Spektrum mengikut masa. Frekuensi tinggi bermakna perubahan lebih laju. Ia bukan ukuran kelajuan atau arah.', 'Doppler spectrogram', 'The spectrum over time. Higher frequency means faster change. It does not measure speed or direction.'],
  env: ['Makmal persekitaran', 'Simpan CSI satu susunan sebagai rujukan, ubah susunan, kemudian bandingkan. Kedudukan peranti mesti sama.', 'Environment lab', 'Save the CSI of one arrangement as a reference, change the arrangement, then compare. The devices must not move.'],
  spectrum: ['Spektrum nRF24', 'nRF24L01+ mengimbas 126 saluran dan mencatat sama ada tenaga melebihi kira-kira -64 dBm pada cip. Ia mengesan WiFi, Bluetooth dan ketuhar gelombang mikro, bukan manusia.', 'nRF24 spectrum', 'The nRF24L01+ sweeps 126 channels and notes whether energy exceeds about -64 dBm at the chip. It sees WiFi, Bluetooth and microwave ovens, not people.'],
  nodes: ['Nod', 'Statistik laporan radio daripada setiap nod. Hilang: nombor turutan yang tidak sampai.', 'Nodes', 'Radio report statistics per node. Lost: sequence numbers that never arrived.'],
  geometry: ['Geometri pautan', 'Jarak dianggar daripada RSSI; ralat boleh dua kali ganda. Jejari Fresnel ialah separuh lebar kawasan paling peka di tengah pautan.', 'Link geometry', 'Distance is estimated from RSSI and can be wrong by a factor of two. The Fresnel radius is half the width of the most sensitive region mid-link.'],
  record: ['Rakaman', 'Bingkai I/Q mentah disimpan dalam pelayar (IndexedDB), maksimum 30000. Halaman mesti dibuka semasa merakam. Eksport fail untuk simpanan kekal.', 'Recording', 'Raw I/Q frames are kept in the browser (IndexedDB), 30000 at most. The page must stay open while recording. Export files for permanent storage.'],
  replay: ['Main semula', 'Bingkai rakaman disalurkan semula ke graf dan 3D. Peranti tidak terlibat dan keputusan kehadiran tidak dikira semula.', 'Playback', 'Recorded frames are fed to the charts and 3D again. The device is not involved and presence decisions are not recomputed.'],
  compare: ['Banding', 'Purata keseluruhan dua sesi. Turun naik di sini dikira dalam pelayar dan tidak sama skala dengan nilai pada peranti.', 'Compare', 'Averages of two whole sessions. Fluctuation here is computed in the browser and is not on the same scale as the device value.'],
  devices: ['Peranti pada router', 'Imbasan ARP. Telefon yang tidur mungkin tidak muncul. Kedudukan peranti tidak diketahui.', 'Devices on the router', 'ARP scan. Sleeping phones may not appear. Device positions are unknown.'],
  health: ['Kesihatan', 'Nilai dibaca daripada ESP32. Beban CPU dikira daripada masa tugas melahu sejak bacaan sebelumnya.', 'Health', 'Values read from the ESP32. CPU load is derived from idle-task time since the previous reading.'],
  netdiag: ['Rangkaian', 'Kiraan sambungan sejak but. Masa balas termasuk WiFi telefon anda.', 'Network', 'Connection counters since boot. Response time includes your phone\'s WiFi.'],
  tasks: ['Tindanan', 'Baki tindanan paling rendah setiap tugas. Bawah 512 bait perlu diperiksa.', 'Stacks', 'Lowest free stack of each task. Below 512 bytes needs attention.'],
  calib: ['Kalibrasi', 'Berlaku sendiri selepas kira-kira satu minit tenang. Kalibrasi semula mengukur 60 saat: kosongkan kawasan dahulu.', 'Calibration', 'Happens by itself after about a quiet minute. Recalibrate measures for 60 seconds: empty the area first.'],
  report: ['Laporan', 'Fail JSON untuk laporan pepijat. Nama rangkaian dan BSSID tidak disertakan.', 'Report', 'A JSON file for bug reports. Network name and BSSID are left out.'],
  ota: ['Muat naik', 'Pilih fail cvismo-ota. Fail disemak: jenis cip, versi, saiz dan tandatangan. Tetapan kekal. Jika firmware baharu gagal hidup, firmware lama dipulihkan. Jangan cabut kuasa.', 'Upload', 'Choose the cvismo-ota file. Chip, version, size and signature are checked. Settings are kept. If the new firmware fails to start, the old one is restored. Do not cut power.'],
  fwinfo: ['Firmware semasa', 'Tandatangan wajib bermakna peranti hanya menerima fail yang ditandatangani dengan kunci yang sepadan. ID kunci ialah cap jari kunci awam.', 'Current firmware', 'Signature required means the device only accepts files signed with the matching key. The key ID is the fingerprint of the public key.'],
  online: ['Kemas kini dalam talian', 'Telefon memuat turun daripada alamat yang anda tetapkan, menyemak SHA-256, kemudian menghantar ke peranti yang menyemak tandatangan. Dashboard menggunakan HTTP biasa, jadi guna pada rangkaian dipercayai sahaja.', 'Online update', 'Your phone downloads from the address you set, checks SHA-256, then sends the file to the device, which checks the signature. The dashboard uses plain HTTP, so use it on a trusted network only.'],
  fwnodes: ['Firmware nod', 'Nod yang disambung ke WiFi mempunyai dashboard sendiri. Nombor di sini datang daripada laporan radio.', 'Node firmware', 'A node joined to WiFi has its own dashboard. The list comes from radio reports.'],
  access: ['Akses peranti', 'Setiap peranti mempunyai kata laluan hotspot rawak. Ia dipaparkan pada port siri semasa persediaan. Simpan di tempat selamat.', 'Device access', 'Every device has its own random hotspot password. It is printed on the serial console during setup. Keep it somewhere safe.'],
  pairing: ['Pasangan nod', 'Kunci radio dijana secara rawak, tidak diterbitkan daripada kata laluan WiFi. Kod pasangan membawa kunci dan saluran: jangan kongsi. Kunci baharu membatalkan semua pasangan lama.', 'Node pairing', 'The radio key is random, not derived from the WiFi password. The pairing code carries the key and channel: do not share it. A new key cancels every old pairing.'],
  intel: ['Kecerdasan isyarat', 'Skor kualiti: kadar bingkai, RSSI dan kehilangan. Perubahan 100% bermakna gerakan tepat pada had. Keyakinan menurun apabila kualiti rendah atau nilai hampir had. Semua ini petunjuk, bukan kebarangkalian yang disahkan.', 'Signal intelligence', 'Quality score uses frame rate, RSSI and loss. A change of 100% means motion is exactly at the threshold. Certainty drops with poor quality or a value near the threshold. These are indicators, not validated probabilities.'],
  experiment: ['Eksperimen', 'Kumpulkan sesi di bawah satu nama dengan catatan. Sesi baharu masuk ke eksperimen aktif. Disimpan dalam pelayar ini.', 'Experiment', 'Group sessions under one name with notes. New sessions join the active experiment. Kept in this browser.'],
  dataset: ['Set data', 'Sandaran menyimpan semua eksperimen, sesi dan semakan integriti dalam satu fail JSON. Had pelayar ialah 30000 bingkai; anggaran saiz dikira daripada bilangan bingkai.', 'Dataset', 'A backup holds all experiments, sessions and integrity checks in one JSON file. The browser limit is 30000 frames; the size estimate is based on the frame count.'],
  backup: ['Sandaran', 'Menyimpan lukisan bilik dan rujukan CSI. Kata laluan tidak pernah disertakan; rakaman dieksport berasingan.', 'Backup', 'Saves the room drawing and CSI references. Passwords are never included; recordings are exported separately.'],
  wifi: ['Tukar WiFi', 'Cvismo dimulakan semula dan belajar semula. Jika gagal bersambung, hotspot Cvismo Radar muncul pada 192.168.4.1.', 'Change WiFi', 'Cvismo restarts and relearns. If it cannot connect, the Cvismo Radar hotspot appears at 192.168.4.1.']
};

translatePage();
$('#lang').textContent = language === 'en' ? 'BM' : 'EN';
$('#lang').addEventListener('click', () => {
  if (Sessions.recording() && !confirm(t('Rakaman akan dihentikan. Tukar bahasa?'))) return;
  try { localStorage.setItem('cvismo.lang', language === 'en' ? 'ms' : 'en'); } catch (e) { return say('Pelayar menyekat storan'); }
  location.reload();
});
window.addEventListener('error', (e) => say(t('Ralat paparan') + ': ' + e.message));
window.addEventListener('unhandledrejection', (e) => say(t('Ralat paparan') + ': ' + (e.reason && e.reason.message || e.reason)));
document.querySelectorAll('nav button').forEach((b) => b.addEventListener('click', () => {
  openTab(b.dataset.tab);
  Views.tab(b.dataset.tab);
  b.scrollIntoView({block: 'nearest', inline: 'center'});
}));
document.addEventListener('click', (e) => {
  const b = e.target.closest('[data-info]');
  if (!b) return;
  const info = INFO[b.dataset.info], at = language === 'en' ? 2 : 0;
  $('#sheetTitle').textContent = info[at];
  $('#sheetText').textContent = info[at + 1];
  $('#sheet').hidden = false;
});
$('#sheet').addEventListener('click', (e) => { if (e.target.id === 'sheet' || e.target.id === 'sheetClose') $('#sheet').hidden = true; });
Views.init();
Sandbox.init();
Lab.init();
Sessions.init();
Experiments.init();
Firmware.init();
redraw(true);
pollCsi();
poll();
