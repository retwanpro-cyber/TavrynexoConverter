#pragma once
// Languages: 0 = English, 1 = Français, 2 = Español, 3 = العربية (RTL), 4 = 中文
#define STRINGS(X) \
X(CAT_VIDEO, L"Video", L"Vidéo", L"Vídeo", L"فيديو", L"视频") \
X(CAT_AUDIO, L"Audio", L"Audio", L"Audio", L"صوت", L"音频") \
X(CAT_IMAGE, L"Image", L"Image", L"Imagen", L"صورة", L"图片") \
X(CAT_DOC, L"Documents", L"Documents", L"Documentos", L"مستندات", L"文档") \
X(CAT_DISC, L"Disc & ISO", L"Disque & ISO", L"Disco e ISO", L"الأقراص و ISO", L"光盘与 ISO") \
X(SUBTITLE, L"Offline media converter", L"Convertisseur multimédia hors ligne", L"Conversor multimedia sin conexión", L"محوّل وسائط يعمل بدون إنترنت", L"离线媒体转换器") \
X(TOOLS, L"Tools", L"Outils", L"Herramientas", L"الأدوات", L"工具") \
X(QUEUE, L"Queue", L"File d'attente", L"Cola", L"قائمة التحويل", L"转换队列") \
X(START, L"Start", L"Démarrer", L"Iniciar", L"بدء", L"开始") \
X(STOP, L"Stop", L"Arrêter", L"Detener", L"إيقاف", L"停止") \
X(REMOVE, L"Remove", L"Retirer", L"Quitar", L"إزالة", L"移除") \
X(CLEAR, L"Clear list", L"Vider", L"Vaciar lista", L"حذف القائمة", L"清空列表") \
X(OPENOUT, L"Output folder", L"Dossier de sortie", L"Carpeta de salida", L"مجلد الإخراج", L"输出文件夹") \
X(SETTINGS, L"Settings", L"Paramètres", L"Ajustes", L"الإعدادات", L"设置") \
X(QUALITY, L"Quality", L"Qualité", L"Calidad", L"الجودة", L"质量") \
X(WAITING, L"Waiting", L"En attente", L"En espera", L"في الانتظار", L"等待中") \
X(DONE, L"Done", L"Terminé", L"Completado", L"اكتمل", L"完成") \
X(FAILED, L"Failed", L"Échec", L"Error", L"فشل", L"失败") \
X(CANCELED, L"Canceled", L"Annulé", L"Cancelado", L"أُلغي", L"已取消") \
X(SOON, L"Soon", L"Bientôt", L"Pronto", L"قريباً", L"即将推出") \
X(OTHERS, L"Other formats", L"Autres formats", L"Otros formatos", L"صيغ أخرى", L"其他格式") \
X(EXTRACT, L"Extract audio", L"Extraire l'audio", L"Extraer audio", L"فصل الصوت", L"提取音频") \
X(DROPHINT, L"Pick a tool above, or drop files here", L"Choisissez un outil ci-dessus ou déposez des fichiers ici", L"Elija una herramienta arriba o suelte archivos aquí", L"اختر أداة من الأعلى أو أفلت الملفات هنا", L"在上方选择工具，或将文件拖放到此处") \
X(NOFFMPEG, L"Engine not found (ffmpeg\\ffmpeg.exe)", L"Moteur introuvable (ffmpeg\\ffmpeg.exe)", L"Motor no encontrado (ffmpeg\\ffmpeg.exe)", L"لم يتم العثور على المحرك (ffmpeg\\ffmpeg.exe)", L"未找到转换引擎 (ffmpeg\\ffmpeg.exe)") \
X(BACK, L"Back", L"Retour", L"Atrás", L"رجوع", L"返回") \
X(CHANGE, L"Change", L"Modifier", L"Cambiar", L"تغيير", L"更改") \
X(SAMEDIR, L"Output to the source folder", L"Sortie dans le dossier source", L"Salida en la carpeta de origen", L"الإخراج إلى نفس مجلد الملف", L"输出到源文件夹") \
X(OPENAFTER, L"Open output folder when finished", L"Ouvrir le dossier à la fin", L"Abrir la carpeta al terminar", L"فتح مجلد الإخراج بعد التحويل", L"完成后打开输出文件夹") \
X(SHUTDOWN, L"Shut down computer when finished", L"Éteindre l'ordinateur à la fin", L"Apagar el equipo al terminar", L"إيقاف تشغيل الكمبيوتر بعد التحويل", L"完成后关闭计算机") \
X(SOUND, L"Play a sound when finished", L"Son à la fin", L"Sonido al terminar", L"إشعار صوتي بالاكتمال", L"完成后播放提示音") \
X(HWACCEL, L"Hardware acceleration (auto)", L"Accélération matérielle (auto)", L"Aceleración por hardware (auto)", L"تسريع العتاد (تلقائي)", L"硬件加速（自动）") \
X(DARK, L"Dark theme", L"Thème sombre", L"Tema oscuro", L"المظهر الداكن", L"深色主题") \
X(THREADS, L"CPU threads", L"Threads CPU", L"Hilos de CPU", L"عدد أنوية المعالج", L"CPU 线程数") \
X(JPGQ, L"JPG quality", L"Qualité JPG", L"Calidad JPG", L"جودة JPG", L"JPG 质量") \
X(WEBPQ, L"WebP quality", L"Qualité WebP", L"Calidad WebP", L"جودة WebP", L"WebP 质量") \
X(LANG, L"Language", L"Langue", L"Idioma", L"اللغة", L"语言") \
X(FILES, L"Files", L"Fichiers", L"Archivos", L"الملفات", L"文件") \
X(PR_OPT, L"Optimum", L"Optimal", L"Óptimo", L"الأمثل", L"最佳") \
X(PR_HIGH, L"High quality", L"Haute qualité", L"Alta calidad", L"جودة عالية", L"高质量") \
X(PR_HEVC, L"Smaller size (HEVC)", L"Taille réduite (HEVC)", L"Menor tamaño (HEVC)", L"حجم أصغر (HEVC)", L"更小体积 (HEVC)") \
X(PR_MED, L"Medium", L"Moyenne", L"Media", L"متوسطة", L"中等") \
X(PR_LOW, L"Low", L"Basse", L"Baja", L"منخفضة", L"低") \
X(PR_COPY, L"Copy stream", L"Copier le flux", L"Copiar flujo", L"نسخ بدون إعادة ترميز", L"直接复制流") \
X(PR_ORIG, L"Original size", L"Taille d'origine", L"Tamaño original", L"الحجم الأصلي", L"原始尺寸") \
X(OPENFILES, L"Media files", L"Fichiers média", L"Archivos multimedia", L"ملفات الوسائط", L"媒体文件") \
X(ALLFILES, L"All files", L"Tous les fichiers", L"Todos los archivos", L"كل الملفات", L"所有文件") \
X(JOIN, L"Join / Mux", L"Fusionner / Mux", L"Unir / Mux", L"دمج الفيديو والصوت", L"合并 / 混流") \
X(CUT, L"Cut & Clip", L"Couper", L"Recortar", L"قص مقطع", L"剪切") \
X(WMRM, L"Remove watermark", L"Retirer le filigrane", L"Quitar marca de agua", L"إزالة العلامة المائية", L"去除水印") \
X(WMADD, L"Add watermark", L"Ajouter un filigrane", L"Añadir marca de agua", L"إضافة علامة مائية", L"添加水印") \
X(MIX, L"Join audio", L"Fusionner l'audio", L"Unir audio", L"دمج الصوت", L"合并音频") \
X(PDFTOOLS, L"PDF tools", L"Outils PDF", L"Herramientas PDF", L"أدوات PDF", L"PDF 工具") \
X(OFFICE, L"Office → PDF", L"Office → PDF", L"Office → PDF", L"Office ← PDF", L"Office → PDF") \
X(EBOOK, L"eBook tools", L"Outils eBook", L"Herramientas eBook", L"أدوات الكتب الإلكترونية", L"电子书工具") \
X(RIPCD, L"Rip audio CD", L"Extraire un CD audio", L"Extraer CD de audio", L"أسطوانة موسيقى إلى ملف", L"抓取音频 CD") \
X(DVDISO, L"DVD/CD → ISO", L"DVD/CD → ISO", L"DVD/CD → ISO", L"DVD/CD إلى ISO", L"DVD/CD → ISO") \
X(ISOCSO, L"ISO ↔ CSO", L"ISO ↔ CSO", L"ISO ↔ CSO", L"ISO ↔ CSO", L"ISO ↔ CSO")

enum StrId {
#define X(id, en, fr, es, ar, zh) S_##id,
  STRINGS(X)
#undef X
  S_COUNT
};

static const wchar_t* const STR_TABLE[S_COUNT][5] = {
#define X(id, en, fr, es, ar, zh) { en, fr, es, ar, zh },
  STRINGS(X)
#undef X
};

static const wchar_t* const LANG_NAMES[5] = { L"English", L"Français", L"Español", L"العربية", L"中文" };
