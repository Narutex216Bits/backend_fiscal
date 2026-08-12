-- ======================================================
-- SCRIPT DE CRIAÇÃO DO BANCO DE DADOS - PDV SAAS
-- Compatível com MariaDB / MySQL
-- ======================================================

-- 1. Cria o banco de dados (se não existir)
CREATE DATABASE IF NOT EXISTS pdv_saas;
USE pdv_saas;

-- ======================================================
-- 2. TABELA: clientes (para futura expansão)
-- ======================================================
CREATE TABLE IF NOT EXISTS clientes (
    id INT AUTO_INCREMENT PRIMARY KEY,
    nome VARCHAR(100) NOT NULL,
    cpf VARCHAR(14) UNIQUE,
    email VARCHAR(100),
    telefone VARCHAR(20),
    endereco VARCHAR(255),
    cidade VARCHAR(50),
    uf CHAR(2),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 3. TABELA: produtos
-- ======================================================
CREATE TABLE IF NOT EXISTS produtos (
    id INT AUTO_INCREMENT PRIMARY KEY,
    codigo VARCHAR(50) NOT NULL UNIQUE,
    descricao VARCHAR(255) NOT NULL,
    preco DECIMAL(10,2) NOT NULL DEFAULT 0.00,
    estoque DECIMAL(10,3) NOT NULL DEFAULT 0.000,
    unidade VARCHAR(10) DEFAULT 'UN',
    ncm VARCHAR(8),                 -- Código NCM (para nota fiscal)
    cest VARCHAR(7),                -- CEST (para substituição tributária)
    cfop VARCHAR(4),                -- CFOP padrão para venda
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_codigo (codigo),
    INDEX idx_descricao (descricao)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 4. TABELA: vendas (cabeçalho da venda)
-- ======================================================
CREATE TABLE IF NOT EXISTS vendas (
    id INT AUTO_INCREMENT PRIMARY KEY,
    pdv_id VARCHAR(50) NOT NULL COMMENT 'Identificador do PDV que fez a venda',
    numero_caixa INT DEFAULT 1,
    cliente_id INT NULL,
    cliente_cpf VARCHAR(14) NULL,
    forma_pagamento VARCHAR(50) NOT NULL,
    total DECIMAL(10,2) NOT NULL DEFAULT 0.00,
    chave_acesso VARCHAR(44) UNIQUE NULL,  -- Chave da NFC-e / NF-e
    protocolo VARCHAR(50) NULL,
    nfe_xml LONGTEXT NULL,                 -- XML da nota (para arquivamento)
    status VARCHAR(20) DEFAULT 'pendente', -- pendente, autorizada, rejeitada, cancelada
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_status (status),
    INDEX idx_pdv (pdv_id),
    INDEX idx_chave (chave_acesso),
    CONSTRAINT fk_venda_cliente FOREIGN KEY (cliente_id) REFERENCES clientes(id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 5. TABELA: itens_venda (detalhe da venda)
-- ======================================================
CREATE TABLE IF NOT EXISTS itens_venda (
    id INT AUTO_INCREMENT PRIMARY KEY,
    venda_id INT NOT NULL,
    produto_codigo VARCHAR(50) NOT NULL,
    descricao VARCHAR(255) NOT NULL,
    quantidade DECIMAL(10,3) NOT NULL,
    valor_unitario DECIMAL(10,2) NOT NULL,
    valor_total DECIMAL(10,2) NOT NULL,
    cfop VARCHAR(4) NULL,       -- CFOP específico do item (se diferente do cabeçalho)
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_venda (venda_id),
    INDEX idx_produto (produto_codigo),
    CONSTRAINT fk_item_venda FOREIGN KEY (venda_id) REFERENCES vendas(id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 6. TABELA: licencas (para o SaaS)
-- ======================================================
CREATE TABLE IF NOT EXISTS licencas (
    id INT AUTO_INCREMENT PRIMARY KEY,
    chave_licenca VARCHAR(50) NOT NULL UNIQUE,
    fingerprint_maquina VARCHAR(255) NOT NULL COMMENT 'Identificador único da máquina (MAC + HD)',
    cliente_id INT NULL,
    store_name VARCHAR(100) NOT NULL,
    data_ativacao TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    data_expiracao DATE NOT NULL,
    status ENUM('ativa', 'inativa', 'expirada') DEFAULT 'ativa',
    max_pdvs INT DEFAULT 1,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_chave (chave_licenca),
    INDEX idx_status (status),
    CONSTRAINT fk_licenca_cliente FOREIGN KEY (cliente_id) REFERENCES clientes(id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 7. TABELA: configuracoes (para parâmetros do sistema)
-- ======================================================
CREATE TABLE IF NOT EXISTS configuracoes (
    id INT AUTO_INCREMENT PRIMARY KEY,
    chave VARCHAR(50) NOT NULL UNIQUE,
    valor TEXT NOT NULL,
    descricao VARCHAR(255) NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 8. TABELA: logs (para auditoria)
-- ======================================================
CREATE TABLE IF NOT EXISTS logs (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    nivel VARCHAR(20) NOT NULL DEFAULT 'INFO', -- INFO, WARNING, ERROR, DEBUG
    modulo VARCHAR(50) NOT NULL,               -- ex: venda, nfe, licenca
    mensagem TEXT NOT NULL,
    dados_extra JSON NULL,                     -- Dados adicionais em formato JSON
    ip_origem VARCHAR(45) NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_nivel (nivel),
    INDEX idx_modulo (modulo),
    INDEX idx_created (created_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ======================================================
-- 9. DADOS INICIAIS (para testes rápidos)
-- ======================================================

-- Inserir alguns produtos de exemplo
INSERT INTO produtos (codigo, descricao, preco, estoque, ncm, cfop) VALUES
('001', 'Arroz Branco 5kg', 25.90, 50.000, '1006.20.00', '5102'),
('002', 'Feijão Preto 1kg', 8.50, 30.000, '0713.33.19', '5102'),
('003', 'Açúcar Refinado 1kg', 4.75, 20.000, '1701.99.00', '5102'),
('004', 'Café Torrado 500g', 12.90, 15.000, '0901.21.00', '5102'),
('005', 'Leite Integral 1L', 5.49, 40.000, '0401.10.10', '5102'),
('006', 'Pão de Forma 500g', 8.90, 10.000, '1905.90.90', '5102'),
('007', 'Refrigerante Cola 2L', 7.99, 25.000, '2202.10.00', '5102');

-- Inserir uma licença de teste (válida por 1 ano)
INSERT INTO licencas (chave_licenca, fingerprint_maquina, store_name, data_expiracao, status) VALUES
('SAAS-ABCD-1234', 'AA:BB:CC:DD:EE:FF-123456', 'Loja de Teste do Zé', DATE_ADD(CURDATE(), INTERVAL 1 YEAR), 'ativa');

-- Inserir configuração padrão do sistema
INSERT INTO configuracoes (chave, valor, descricao) VALUES
('SEFAZ_AMBIENTE', '2', '1=Produção, 2=Homologação'),
('SEFAZ_UF', 'SP', 'UF do emitente'),
('SEFAZ_CSC_TOKEN', '', 'CSC Token da SEFAZ (preencher em produção)'),
('SEFAZ_CSC_ID', '', 'CSC ID da SEFAZ (preencher em produção)');

-- ======================================================
-- 10. PRIVILÉGIOS (OPCIONAL - ajuste conforme seu usuário)
-- ======================================================
-- Se você tiver um usuário específico, pode criar e dar permissões:
-- CREATE USER 'pdv_user'@'localhost' IDENTIFIED BY 'senha_segura';
-- GRANT ALL PRIVILEGES ON pdv_saas.* TO 'pdv_user'@'localhost';
-- FLUSH PRIVILEGES;

-- ======================================================
-- FIM DO SCRIPT
-- ======================================================