using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Data;
using System.Drawing;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using System.Xml;
using System.Windows;

namespace ClawLauncher
{
    public struct ClawConfig
    {
        // Video
        public Point Resolution;
        public float Scale;
        public bool bVerticalSync;
        public bool bFullscreen;
        public bool bFullscreenDesktop;

        // Audio
        public int Frequency;
        public int SoundChannels;
        public int MixingChannels;
        public int ChunkSize;
        public int SoundVolume;
        public int MusicVolume;
        public bool bSoundOn;
        public bool bMusicOn;
        
        // File del gioco
        public string RezArchivePath;
        public string ZipArchivePath;
        public string SavesFilePath;
        public int ResourceCacheSize;
    }

    public partial class ClawOptions : Form
    {
        private ClawConfig m_ClawConfig;

        public ClawOptions()
        {
            InitializeComponent();

            CenterToScreen();

            String configPath = ClawLauncherForm.ClawConfigPath;
            m_ClawConfig = ParseClawConfig(configPath);

            SetupControlsFromConfig(m_ClawConfig);
        }

        private void SaveOptionsToConfig()
        {
            // I tre bottoni non usano questi valori
            object o = null;
            EventArgs e = null;

            Video_ApplyChangesButton_Click(o, e);
            Audio_ApplyChangesButton_Click(o, e);
            Assets_ApplyChangesButton_Click(o, e);
        }

        private ClawConfig ParseClawConfig(String configPath)
        {
            ClawConfig config = new ClawConfig();

            XmlDocument configDoc = new XmlDocument();
            configDoc.Load(configPath);

            XmlElement root = configDoc.DocumentElement;

            // ============= Video ==============
            XmlNode videoRoot = root.SelectSingleNode("Display");

            config.Resolution.X = int.Parse(videoRoot.SelectSingleNode("Size").Attributes["width"].Value);
            config.Resolution.Y = int.Parse(videoRoot.SelectSingleNode("Size").Attributes["height"].Value);
            config.Scale = float.Parse(videoRoot.SelectSingleNode("Scale").InnerText);
            config.bVerticalSync = bool.Parse(videoRoot.SelectSingleNode("UseVerticalSync").InnerText);
            config.bFullscreen = bool.Parse(videoRoot.SelectSingleNode("IsFullscreen").InnerText);
            config.bFullscreenDesktop = bool.Parse(videoRoot.SelectSingleNode("IsFullscreenDesktop").InnerText);

            // ============= Audio ==============
            XmlNode audioRoot = root.SelectSingleNode("Audio");

            config.Frequency = int.Parse(audioRoot.SelectSingleNode("Frequency").InnerText);
            config.SoundChannels = int.Parse(audioRoot.SelectSingleNode("SoundChannels").InnerText);
            config.MixingChannels = int.Parse(audioRoot.SelectSingleNode("MixingChannels").InnerText);
            config.SoundVolume = int.Parse(audioRoot.SelectSingleNode("SoundVolume").InnerText);
            config.MusicVolume = int.Parse(audioRoot.SelectSingleNode("MusicVolume").InnerText);
            config.bSoundOn = bool.Parse(audioRoot.SelectSingleNode("SoundOn").InnerText);
            config.bMusicOn = bool.Parse(audioRoot.SelectSingleNode("MusicOn").InnerText);

            // ============= File del gioco ==============
            XmlNode assetsRoot = root.SelectSingleNode("Assets");

            config.RezArchivePath = assetsRoot.SelectSingleNode("RezArchive").InnerText;
            config.ZipArchivePath = assetsRoot.SelectSingleNode("CustomArchive").InnerText;
            config.SavesFilePath = assetsRoot.SelectSingleNode("SavesFile").InnerText;
            config.ResourceCacheSize = int.Parse(assetsRoot.SelectSingleNode("ResourceCacheSize").InnerText);

            // ============= Console ==============
            XmlNode consoleRoot = root.SelectSingleNode("Console");

            // ============= Gioco ==============
            XmlNode gameplayRoot = root.SelectSingleNode("Gameplay");

            return config;
        }

        void SetupControlsFromConfig(ClawConfig config)
        {
            // ============= Video ==============

            // Risoluzione
            Video_ResolutionComboBox.SelectedItem =
                Video_ResolutionComboBox.Items[Video_ResolutionComboBox.Items.Count - 1];
            string resolutionCmpText = config.Resolution.X + "x" + config.Resolution.Y;
            foreach (var item in Video_ResolutionComboBox.Items)
            {
                string cbItemStr = item.ToString();
                if (cbItemStr.Contains(resolutionCmpText))
                {
                    Video_ResolutionComboBox.SelectedItem = item;
                    break;
                }
            }

            // Ingrandimento
            Video_ScaleTextBox.Text = config.Scale.ToString();

            // Sincronia verticale
            if (config.bVerticalSync)
            {
                Video_VerticalSyncCheckBox.Checked = true;
            }
            else
            {
                Video_VerticalSyncCheckBox.Checked = false;
            }

            // Finestra o schermo intero
            if (!config.bFullscreen && !config.bFullscreenDesktop)
            {
                // In finestra
                Video_DisplayModeComboBox.SelectedItem =
                    Video_DisplayModeComboBox.Items[0];
            }
            else if (config.bFullscreen)
            {
                // Schermo intero alla risoluzione del desktop
                Video_DisplayModeComboBox.SelectedItem =
                    Video_DisplayModeComboBox.Items[2];
            }
            else
            {
                // Schermo intero
                Video_DisplayModeComboBox.SelectedItem =
                    Video_DisplayModeComboBox.Items[1];
            }

            if (config.bFullscreen || config.bFullscreenDesktop)
            {
                // Risoluzione scelta a mano
                Video_ResolutionComboBox.SelectedItem =
                    Video_ResolutionComboBox.Items[Video_ResolutionComboBox.Items.Count - 1];

                Video_ResolutionComboBox.Enabled = false;
            }

            // ============= Audio ==============
            {
                // Frequenza
                Audio_FrequencyComboBox.SelectedItem =
                    Audio_FrequencyComboBox.Items[Audio_FrequencyComboBox.Items.Count - 1];
                string cmpText = config.Frequency.ToString();
                foreach (var item in Audio_FrequencyComboBox.Items)
                {
                    string cbItemStr = item.ToString();
                    if (cbItemStr.Contains(cmpText))
                    {
                        Audio_FrequencyComboBox.SelectedItem = item;
                        break;
                    }
                }

                // Canali del suono, sempre gli stessi
                Audio_3DSoundChannelsComboBox.SelectedItem = Audio_3DSoundChannelsComboBox.Items[0];

                // Suoni insieme
                Audio_MixingChannelsSlider.Value = config.MixingChannels;
                Audio_MixingChannelsTextBox.Text = config.MixingChannels.ToString();

                // Volume dei suoni
                Audio_SoundVolumeSlider.Value = config.SoundVolume;
                Audio_SoundVolumeTextBox.Text = config.SoundVolume.ToString();

                // Volume della musica
                Audio_MusicVolumeSlider.Value = config.MusicVolume;
                Audio_MusicVolumeTextBox.Text = config.MusicVolume.ToString();

                // Suoni accesi
                Audio_SoundOnCheckBox.Checked = config.bSoundOn;

                // Musica accesa
                Audio_MusicOnCheckBox.Checked = config.bMusicOn;
            }

            // ============= File del gioco ==============
            Assets_RezArchivePathTextBox.Text = config.RezArchivePath;
            Assets_ZipArchivePathTextBox.Text = config.ZipArchivePath;
            Assets_SavesFilePathTextBox.Text = config.SavesFilePath;
            Assets_ResCacheSizeTextBox.Text = config.ResourceCacheSize.ToString();
        }

        private void label3_Click(object sender, EventArgs e)
        {

        }

        private void checkBox1_CheckedChanged(object sender, EventArgs e)
        {

        }

        private void OkButton_Click(object sender, EventArgs e)
        {
            SaveOptionsToConfig();
            this.Close();
        }

        private void CancelButton_Click(object sender, EventArgs e)
        {
            this.Close();
        }

        private void Audio_MixingChannelsSlider_Scroll(object sender, EventArgs e)
        {
            Audio_MixingChannelsTextBox.Text = Audio_MixingChannelsSlider.Value.ToString();
        }

        private void Audio_SoundVolumeSlider_Scroll(object sender, EventArgs e)
        {
            Audio_SoundVolumeTextBox.Text = Audio_SoundVolumeSlider.Value.ToString();
        }

        private void Audio_MusicVolumeSlider_Scroll(object sender, EventArgs e)
        {
            Audio_MusicVolumeTextBox.Text = Audio_MusicVolumeSlider.Value.ToString();
        }

        private void Assets_RezArchivePathChooseButton_Click(object sender, EventArgs e)
        {
            OpenFileDialog ofd = new OpenFileDialog();
            ofd.FileName = "CLAW.REZ";
            ofd.Filter = "REZ files (*.REZ)|*.rez";
            if (ofd.ShowDialog() == System.Windows.Forms.DialogResult.OK)
            {
                Assets_RezArchivePathTextBox.Text = ofd.FileName;
            }
        }

        private void Assets_ZipArchivePathChooseButton_Click(object sender, EventArgs e)
        {
            OpenFileDialog ofd = new OpenFileDialog();
            ofd.FileName = "ASSETS.ZIP";
            ofd.Filter = "ZIP files (*.ZIP)|*.zip";
            if (ofd.ShowDialog() == System.Windows.Forms.DialogResult.OK)
            {
                Assets_ZipArchivePathTextBox.Text = ofd.FileName;
            }
        }

        private void Assets_SavesFilePathChooseButton_Click(object sender, EventArgs e)
        {
            OpenFileDialog ofd = new OpenFileDialog();
            ofd.FileName = "SAVES.XML";
            ofd.Filter = "XML files (*.XML)|*.xml";
            if (ofd.ShowDialog() == System.Windows.Forms.DialogResult.OK)
            {
                Assets_SavesFilePathTextBox.Text = ofd.FileName;
            }
        }

        private void Video_ApplyChangesButton_Click(object sender, EventArgs e)
        {
            XmlDocument configDoc = new XmlDocument();
            configDoc.Load(ClawLauncherForm.ClawConfigPath);

            XmlElement root = configDoc.DocumentElement;

            // ============= Video ==============
            XmlNode videoRoot = root.SelectSingleNode("Display");
            try
            {
                // Risoluzione
                if (!Video_ResolutionComboBox.SelectedItem.ToString().Contains("Custom"))
                {
                    string resolutionStr = Video_ResolutionComboBox.SelectedItem.ToString();
                    string widthStr = resolutionStr.Split('x')[0];
                    string heightStr = resolutionStr.Split('x').Last();
                    heightStr = heightStr.Split(' ')[0];

                    videoRoot.SelectSingleNode("Size").Attributes["width"].InnerText = widthStr;
                    videoRoot.SelectSingleNode("Size").Attributes["height"].InnerText = heightStr;
                }

                // Ingrandimento
                float dummy = 0;
                if (float.TryParse(Video_ScaleTextBox.Text, out dummy))
                {
                    videoRoot.SelectSingleNode("Scale").InnerText = Video_ScaleTextBox.Text;
                }

                // Sincronia verticale
                videoRoot.SelectSingleNode("UseVerticalSync").InnerText = Video_VerticalSyncCheckBox.Checked.ToString().ToLower();

                // Finestra o schermo intero
                string displayModeStr = Video_DisplayModeComboBox.SelectedItem.ToString();
                if (displayModeStr.Equals("Windowed Fullscreen"))
                {
                    videoRoot.SelectSingleNode("IsFullscreen").InnerText = "false";
                    videoRoot.SelectSingleNode("IsFullscreenDesktop").InnerText = "true";

                    videoRoot.SelectSingleNode("Size").Attributes["width"].InnerText = Screen.PrimaryScreen.Bounds.Width.ToString();
                    videoRoot.SelectSingleNode("Size").Attributes["height"].InnerText = Screen.PrimaryScreen.Bounds.Height.ToString();

                    // Risoluzione scelta a mano
                    Video_ResolutionComboBox.SelectedItem =
                        Video_ResolutionComboBox.Items[Video_ResolutionComboBox.Items.Count - 1];
                }
                else if (displayModeStr.Equals("Fullscreen"))
                {
                    videoRoot.SelectSingleNode("IsFullscreen").InnerText = "true";
                    videoRoot.SelectSingleNode("IsFullscreenDesktop").InnerText = "false";

                    videoRoot.SelectSingleNode("Size").Attributes["width"].InnerText = Screen.PrimaryScreen.Bounds.Width.ToString();
                    videoRoot.SelectSingleNode("Size").Attributes["height"].InnerText = Screen.PrimaryScreen.Bounds.Height.ToString();

                    // Risoluzione scelta a mano
                    Video_ResolutionComboBox.SelectedItem =
                        Video_ResolutionComboBox.Items[Video_ResolutionComboBox.Items.Count - 1];
                }
                else
                {
                    videoRoot.SelectSingleNode("IsFullscreen").InnerText = "false";
                    videoRoot.SelectSingleNode("IsFullscreenDesktop").InnerText = "false";
                }
            }
            catch (Exception ex)
            {
                MessageBox.Show("Something went wrong: \n\n" + ex.Message + "\n\nNo changes were made in Video section !", "Error applying changes", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }

            // ============= Video ==============
            XmlNode audioRoot = root.SelectSingleNode("Audio");
            try
            {
                // Frequenza
                string frequencyStr = Audio_FrequencyComboBox.SelectedItem.ToString();
                if (frequencyStr.Equals("11025 Hz"))
                {
                    audioRoot.SelectSingleNode("Frequency").InnerText = "11025";
                }
                else if (frequencyStr.Equals("22050 Hz"))
                {
                    audioRoot.SelectSingleNode("Frequency").InnerText = "22050";
                }
                if (frequencyStr.Equals("44100 Hz"))
                {
                    audioRoot.SelectSingleNode("Frequency").InnerText = "44100";
                }

                // Suoni insieme
                audioRoot.SelectSingleNode("MixingChannels").InnerText = Audio_MixingChannelsTextBox.Text;

                // Volume dei suoni
                audioRoot.SelectSingleNode("SoundVolume").InnerText = Audio_SoundVolumeTextBox.Text;

                // Volume della musica
                audioRoot.SelectSingleNode("MusicVolume").InnerText = Audio_MusicVolumeTextBox.Text;

                // Suoni accesi
                audioRoot.SelectSingleNode("SoundOn").InnerText = Audio_SoundOnCheckBox.Checked.ToString().ToLower();

                // Musica accesa
                audioRoot.SelectSingleNode("MusicOn").InnerText = Audio_MusicOnCheckBox.Checked.ToString().ToLower();
            }
            catch (Exception ex)
            {
                MessageBox.Show("Something went wrong: \n\n" + ex.Message + "\n\nNo changes were made in Audio section !", "Error applying changes", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
            

            configDoc.Save(ClawLauncherForm.ClawConfigPath);
        }

        private void Audio_ApplyChangesButton_Click(object sender, EventArgs e)
        {
            XmlDocument configDoc = new XmlDocument();
            configDoc.Load(ClawLauncherForm.ClawConfigPath);

            XmlElement root = configDoc.DocumentElement;

            // ============= Audio ==============
            XmlNode audioRoot = root.SelectSingleNode("Audio");
            try
            {
                // Frequenza
                string frequencyStr = Audio_FrequencyComboBox.SelectedItem.ToString();
                if (frequencyStr.Equals("11025 Hz"))
                {
                    audioRoot.SelectSingleNode("Frequency").InnerText = "11025";
                }
                else if (frequencyStr.Equals("22050 Hz"))
                {
                    audioRoot.SelectSingleNode("Frequency").InnerText = "22050";
                }
                if (frequencyStr.Equals("44100 Hz (Recommended)"))
                {
                    audioRoot.SelectSingleNode("Frequency").InnerText = "44100";
                }

                // Suoni insieme
                audioRoot.SelectSingleNode("MixingChannels").InnerText = Audio_MixingChannelsTextBox.Text;

                // Volume dei suoni
                audioRoot.SelectSingleNode("SoundVolume").InnerText = Audio_SoundVolumeTextBox.Text;

                // Volume della musica
                audioRoot.SelectSingleNode("MusicVolume").InnerText = Audio_MusicVolumeTextBox.Text;

                // Suoni accesi
                audioRoot.SelectSingleNode("SoundOn").InnerText = Audio_SoundOnCheckBox.Checked.ToString().ToLower();

                // Musica accesa
                audioRoot.SelectSingleNode("MusicOn").InnerText = Audio_MusicOnCheckBox.Checked.ToString().ToLower();
            }
            catch (Exception ex)
            {
                MessageBox.Show("Something went wrong: \n\n" + ex.Message + "\n\nNo changes were made in Audio section !", "Error applying changes", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }


            configDoc.Save(ClawLauncherForm.ClawConfigPath);
        }

        private void Assets_ApplyChangesButton_Click(object sender, EventArgs e)
        {
            XmlDocument configDoc = new XmlDocument();
            configDoc.Load(ClawLauncherForm.ClawConfigPath);

            XmlElement root = configDoc.DocumentElement;

            // ============= File del gioco ==============
            XmlNode assetsRoot = root.SelectSingleNode("Assets");
            try
            {
                // Archivio REZ
                assetsRoot.SelectSingleNode("RezArchive").InnerText = Assets_RezArchivePathTextBox.Text;

                // Archivio ZIP
                assetsRoot.SelectSingleNode("CustomArchive").InnerText = Assets_ZipArchivePathTextBox.Text;

                // File dei salvataggi
                assetsRoot.SelectSingleNode("SavesFile").InnerText = Assets_SavesFilePathTextBox.Text;

                // Memoria per le risorse
                assetsRoot.SelectSingleNode("ResourceCacheSize").InnerText = Assets_ResCacheSizeTextBox.Text;
            }
            catch (Exception ex)
            {
                MessageBox.Show("Something went wrong: \n\n" + ex.Message + "\n\nNo changes were made in Assets section !", "Error applying changes", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }


            configDoc.Save(ClawLauncherForm.ClawConfigPath);
        }

        private void Video_ScaleTextBox_TextChanged(object sender, EventArgs e)
        {
            
        }

        private void Video_DisplayModeComboBox_SelectedIndexChanged(object sender, EventArgs e)
        {
            if (Video_DisplayModeComboBox.SelectedItem.ToString().Equals("Windowed"))
            {
                Video_ResolutionComboBox.Enabled = true;
            }
            else
            {
                Video_ResolutionComboBox.Enabled = false;

                // Risoluzione scelta a mano
                Video_ResolutionComboBox.SelectedItem =
                    Video_ResolutionComboBox.Items[Video_ResolutionComboBox.Items.Count - 1];
            }
        }
    }
}
